#include "preselection.h"
#include <TChain.h>
#include <TSystem.h>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
const char* sampleNames[kNSamples] = {"signal", "hyperon", "beam", "dirt", "cosmic"};
const char* stageNames[kNStages] = {"initial", "reco_fv", "nu_score", "bcfm", "flash_time"};
const char* reasonNames[kNInvalidReasons] = {
    "no_nu_slice", "missing_slice_vector", "slice_index_out_of_range",
    "nonfinite_reco_value", "invalid_weight"
};
void writeCount(std::ostream& out, const WeightedCount& c) {
    out << c.raw << ',' << c.sumW << ',' << c.sumW2;
}
std::ofstream openCSV(const std::string& filename) {
    std::ofstream out(filename);
    if (!out) throw std::runtime_error("Cannot write " + filename);
    out << std::setprecision(17);
    return out;
}
}

void runPreselection()
{
    const char* data = std::getenv("SBND_DATA");
    if (!data || !*data) throw std::runtime_error("SBND_DATA is not set");
    const std::string base = std::string(data) + "/hyperons/dev";
    const std::string inputFilename = base + "/event_classification/eventClassification_output.root";
    const std::string outputFilename = base + "/preselection/preselection_output.root";
    const std::string outputDir = base + "/preselection/csv";

    TChain chain("tree");
    if (chain.Add(inputFilename.c_str(), 0) != 1 || chain.GetEntries() <= 0 || chain.LoadTree(0) < 0) {
        throw std::runtime_error("Cannot load input tree: " + inputFilename);
    }
    for (const char* name : {"eventWeight", "potWeight", "genieHypWeight", "sampleType", "nuSliceIdx",
                             "sliceVtxX", "sliceVtxY", "sliceVtxZ", "sliceNuScore",
                             "sliceBaryFlashScore", "sliceBaryFlashTime"}) {
        if (!chain.GetBranch(name)) throw std::runtime_error(std::string("Missing required branch: ") + name);
    }
    std::cout << "Input: " << inputFilename << "\nEntries: " << chain.GetEntries() << '\n';
    PreselectionCuts cuts;
    preselection selector(&chain);
    const PreselectionResults r = selector.Loop(cuts, outputFilename);
    if (gSystem->mkdir(outputDir.c_str(), true) != 0 && gSystem->AccessPathName(outputDir.c_str())) {
        throw std::runtime_error("Could not create output directory: " + outputDir);
    }
    {
        auto out = openCSV(outputDir + "/preselection_cumulative.csv");
        out << "stage,sample,raw,sumW,sumW2,efficiency,purity\n";
        for (int s = 0; s < kNStages; ++s) {
            for (int c = 0; c < kNSamples; ++c) {
                out << stageNames[s] << ',' << sampleNames[c] << ',';
                writeCount(out, r.cutflow[s][c]);
                out << ',' << r.efficiency(static_cast<SelectionStage>(s))
                    << ',' << r.purity(static_cast<SelectionStage>(s)) << '\n';
            }
        }
    }
    {
        auto out = openCSV(outputDir + "/preselection_independent.csv");
        out << "cut,sample,pass_raw,pass_sumW,pass_sumW2,fail_raw,fail_sumW,fail_sumW2\n";
        for (int s = 1; s < kNStages; ++s) {
            for (int c = 0; c < kNSamples; ++c) {
                out << stageNames[s] << ',' << sampleNames[c] << ',';
                writeCount(out, r.independentPass[s][c]);
                out << ',';
                writeCount(out, r.independentFail[s][c]);
                out << '\n';
            }
        }
    }
    {
        auto out = openCSV(outputDir + "/preselection_patterns.csv");
        out << "pattern,pass_reco_fv,pass_nu_score,pass_bcfm,pass_flash_time,sample,raw,sumW,sumW2\n";
        for (int p = 0; p < kNCutPatterns; ++p) {
            for (int c = 0; c < kNSamples; ++c) {
                out << p;
                for (int bit = 0; bit < kNPhysicsCuts; ++bit) out << ',' << ((p >> bit) & 1);
                out << ',' << sampleNames[c] << ',';
                writeCount(out, r.cutPatterns[p][c]);
                out << '\n';
            }
        }
    }
    {
        auto out = openCSV(outputDir + "/preselection_invalid.csv");
        out << "reason,sample,raw,sumW,sumW2\n";
        for (int reason = 0; reason < kNInvalidReasons; ++reason) {
            for (int c = 0; c < kNSamples; ++c) {
                out << reasonNames[reason] << ',' << sampleNames[c] << ',';
                writeCount(out, r.invalidEvents[reason][c]);
                out << '\n';
            }
        }
        out << "invalid_sample_type,all," << r.invalidSampleType << ",,\n";
        out << "invalid_weight_all,all," << r.invalidWeight << ",,\n";
        out << "invalid_slice_unique,all," << r.invalidSlice << ",,\n";
        out << "unreadable_entries,all," << r.unreadableEntries << ",,\n";
        out << "valid_slice,all," << r.validSlice << ",,\n";
    }
    {
        auto out = openCSV(outputDir + "/preselection_metadata.csv");
        out << "parameter,value\n"
            << "target_POT,1e21\n"
            << "reco_vtx_x_abs_max," << cuts.recoVtxXMax << '\n'
            << "reco_vtx_y_abs_max," << cuts.recoVtxYMax << '\n'
            << "reco_vtx_z_min," << cuts.recoVtxZMin << '\n'
            << "reco_vtx_z_max," << cuts.recoVtxZMax << '\n'
            << "nu_score_min_exclusive," << cuts.nuScore.value << '\n'
            << "bcfm_min_exclusive," << cuts.bcfm.value << '\n'
            << "dent_applied,false\n"
            << "flash_time_applied,true\n"
            << "flash_time_min_inclusive," << cuts.flashTimeMin << '\n'
            << "flash_time_max_inclusive," << cuts.flashTimeMax << '\n'
            << "multiplicity_cuts_applied,false\n"
            << "weight_definition,eventWeight=potWeight*genieHypWeight\n"
            << "sample_type_0,signal\n"
            << "sample_type_1,hyperon\n"
            << "sample_type_2,beam\n"
            << "sample_type_3,dirt\n"
            << "sample_type_4,cosmic\n"
            << "pattern_bit_0,reco_fv\n"
            << "pattern_bit_1,nu_score\n"
            << "pattern_bit_2,bcfm\n"
            << "pattern_bit_3,flash_time\n";
    }
    {
        auto out = openCSV(outputDir + "/preselection.csv");
        out << "cut,signal,hyperon,beam,dirt,cosmic\n";
        for (int s = 0; s < kNStages; ++s) {
            out << stageNames[s] << ',' << r.cutflow[s][kSignal].sumW << ','
                << r.cutflow[s][kHyperon].sumW << ',' << r.cutflow[s][kBeam].sumW << ','
                << r.cutflow[s][kDirt].sumW << ',' << r.cutflow[s][kCosmic].sumW << '\n';
        }
    }
    std::cout << "\nFinal efficiency=" << r.efficiency() << " purity=" << r.purity()
              << " eff*pur=" << r.effPur() << "\nWrote CSV outputs to " << outputDir << "/\n";
}
