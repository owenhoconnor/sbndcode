#include "PIDUtils.h"
#include "TChain.h"
#include "TTreeReader.h"
#include "TTreeReaderValue.h"
#include "TH1D.h"
#include "THStack.h"
#include "TCanvas.h"
#include "TLegend.h"
#include "TFile.h"
#include "TNamed.h"
#include "TParameter.h"
#include "TSystem.h"
#include "TStyle.h"
#include <array>
#include <memory>
#include <vector>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <stdexcept>

using namespace PID;

void pidPerformance(const std::string& input, const std::string& output,
                    const std::string& mode = "inclusive",
                    const std::string& treeName = "tree",
                    bool weighted = false, double minPurity = 0.0) {
    AcceptEvent(Signal, mode); // validate mode
    if (minPurity < 0 || minPurity > 1 || !std::isfinite(minPurity))
        throw std::runtime_error("Invalid purity threshold");
    TChain chain(treeName.c_str());
    if (!chain.Add(input.c_str()) || chain.GetEntries() <= 0)
        throw std::runtime_error("No input entries: " + input);
    TTreeReader reader(&chain);
    TTreeReaderValue<int> sample(reader, "sampleType");
    TTreeReaderValue<float> weight(reader, "eventWeight");
    TTreeReaderValue<std::vector<int>> keys(reader, "pfpKey");
    TTreeReaderValue<std::vector<int>> nuSlice(reader, "pfpIsNuSlice");
    TTreeReaderValue<std::vector<int>> uniqueTrack(reader, "pfpHasUniqueTrack");
    TTreeReaderValue<std::vector<int>> pdg(reader, "pfpTruePDG");
    TTreeReaderValue<std::vector<int>> hits(reader, "pfpNMatchedHits");
    TTreeReaderValue<std::vector<float>> purity(reader, "pfpTruthPurity");
    // Read vector<bool> as a whole, avoiding its proxy-element complications.
    using BoolReader = TTreeReaderValue<std::vector<bool>>;
    using FloatReader = TTreeReaderValue<std::vector<float>>;
    std::array<std::unique_ptr<BoolReader>, kNPlanes> validChi2, validPIDA;
    std::array<std::array<std::unique_ptr<FloatReader>, NObservables>, kNPlanes> scores;
    using Hist = std::unique_ptr<TH1D>;
    Hist hist[kNPlanes][NObservables][NSpecies];
    for (int p = 0; p < kNPlanes; ++p) {
        const std::string suffix = "Plane" + std::to_string(p);
        validChi2[p] = std::make_unique<BoolReader>(reader, ("pfpHasChi2PID" + suffix).c_str());
        validPIDA[p] = std::make_unique<BoolReader>(reader, ("pfpHasPIDA" + suffix).c_str());
        for (int o = 0; o < NObservables; ++o) {
            scores[p][o] = std::make_unique<FloatReader>(reader, ("pfp" + observableNames[o] + suffix).c_str());
            for (int s = 0; s < NSpecies; ++s) {
                const auto name = "h" + observableNames[o] + suffix + "_" + speciesNames[s];
                hist[p][o][s] = std::make_unique<TH1D>(name.c_str(), "", 100, 0., maxima[o]);
                hist[p][o][s]->SetDirectory(nullptr);
                hist[p][o][s]->Sumw2();
                hist[p][o][s]->SetFillColor(colours[s]);
                hist[p][o][s]->SetLineColor(kBlack);
            }
        }
    }
    Long64_t events = 0, selected = 0;
    Long64_t total[NSpecies] = {}, available[kNPlanes][NObservables][NSpecies] = {};
    Long64_t eventCounts[5] = {};
    while (reader.Next()) {
        ++events;
        if (!AcceptEvent(*sample, mode)) continue;
        ++selected;
        ++eventCounts[*sample];
        const double w = weighted ? *weight : 1.;
        if (!std::isfinite(w) || w < 0) throw std::runtime_error("Invalid event weight");
        const auto n = keys->size();
        auto check = [&](std::size_t size) {
            if (size != n) throw std::runtime_error("PFP branch size mismatch at entry " + std::to_string(reader.GetCurrentEntry()));
        };
        check(nuSlice->size()); check(uniqueTrack->size()); check(pdg->size());
        check(hits->size()); check(purity->size());
        for (int p = 0; p < kNPlanes; ++p) {
            check((**validChi2[p]).size()); check((**validPIDA[p]).size());
            for (int o = 0; o < NObservables; ++o) check((**scores[p][o]).size());
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (!nuSlice->at(i) || !uniqueTrack->at(i)) continue;
            const bool matched = hits->at(i) > 0 && std::isfinite(purity->at(i)) && purity->at(i) >= minPurity;
            const auto s = GetSpecies(pdg->at(i), matched);
            ++total[s];
            for (int p = 0; p < kNPlanes; ++p) {
                for (int o = 0; o < NObservables; ++o) {
                    const bool valid = o == PIDA ? (**validPIDA[p]).at(i) : (**validChi2[p]).at(i);
                    if (!valid) continue;
                    const float value = (**scores[p][o]).at(i);
                    if (!std::isfinite(value) || value < 0) throw std::runtime_error("Invalid score with valid PID flag");
                    ++available[p][o][s];
                    hist[p][o][s]->Fill(value, w);
                }
            }
        }
    }
    if (events != chain.GetEntries() || reader.GetEntryStatus() != TTreeReader::kEntryBeyondEnd)
        throw std::runtime_error("Reader stopped early; check branch names and types");
    if (!selected) throw std::runtime_error("No events passed study mode");
    gSystem->mkdir((output + "/figures").c_str(), true);
    TFile out((output + "/histograms.root").c_str(), "RECREATE");
    if (out.IsZombie()) throw std::runtime_error("Cannot create output ROOT file");
    TNamed("input", input.c_str()).Write();
    TNamed("mode", mode.c_str()).Write();
    TNamed("treeName", treeName.c_str()).Write();
    TParameter<int>("weighted", weighted).Write();
    TParameter<double>("minPurity", minPurity).Write();
    std::ofstream csv(output + "/availability.csv");
    if (!csv) throw std::runtime_error("Cannot create availability CSV");
    csv << "plane,observable,species,eligible,valid,availability,underflow_weight,overflow_weight\n";
    for (int p = 0; p < kNPlanes; ++p) {
        for (int o = 0; o < NObservables; ++o) {
            for (int s = 0; s < NSpecies; ++s) {
                auto& h = hist[p][o][s];
                h->Write();
                csv << p << ',' << observableNames[o] << ',' << speciesNames[s] << ',' << total[s] << ',' << available[p][o][s] << ',';
                if (total[s]) csv << double(available[p][o][s])/total[s];
                csv << ',' << h->GetBinContent(0) << ',' << h->GetBinContent(h->GetNbinsX()+1) << '\n';
            }
        }
    }
    gStyle->SetOptStat(0);
    for (int o = 0; o < NObservables; ++o) {
        for (bool normalised : {false, true}) {
            const auto name = observableNames[o] + (normalised ? "_normalised" : "_stacked");
            // Keep histograms, stacks and legends alive until the canvas is saved.
            std::array<std::unique_ptr<THStack>, kNPlanes> stacks;
            std::array<std::unique_ptr<TLegend>, kNPlanes> legends;
            Hist shapes[kNPlanes][NSpecies];
            TCanvas canvas(name.c_str(), name.c_str(), 1500, 500);
            canvas.Divide(3, 1);
            for (int p = 0; p < kNPlanes; ++p) {
                canvas.cd(p+1);
                gPad->SetLeftMargin(0.13);
                const std::string title = "Plane " + std::to_string(p) + ";" + observableNames[o] + ";" + (normalised ? "Fraction per bin" : (weighted ? "Weighted PFPs" : "Reconstructed PFPs"));
                stacks[p] = std::make_unique<THStack>((name+std::to_string(p)).c_str(), title.c_str());
                legends[p] = std::make_unique<TLegend>(0.55, 0.59, 0.89, 0.89);
                legends[p]->SetBorderSize(0);
                legends[p]->SetTextSize(0.027);
                for (int s = 0; s < NSpecies; ++s) {
                    TH1D* h = hist[p][o][s].get();
                    if (normalised) {
                        shapes[p][s].reset(static_cast<TH1D*>(h->Clone((std::string(h->GetName())+"_shape").c_str())));
                        h = shapes[p][s].get();
                        h->SetDirectory(nullptr);
                        const double integral = h->Integral(0, h->GetNbinsX()+1);
                        if (integral > 0) h->Scale(1./integral);
                        h->SetFillStyle(0);
                        h->SetLineColor(colours[s]);
                        h->SetLineWidth(2);
                    }
                    stacks[p]->Add(h);
                    legends[p]->AddEntry(h, speciesNames[s].c_str(), normalised ? "l" : "f");
                }
                stacks[p]->Draw(normalised ? "NOSTACK HIST" : "HIST");
                if (stacks[p]->GetMaximum(normalised ? "nostack" : "") > 0)
                    stacks[p]->SetMaximum(1.35*stacks[p]->GetMaximum(normalised ? "nostack" : ""));
                legends[p]->Draw();
            }
            canvas.SaveAs((output+"/figures/"+name+".png").c_str());
            canvas.SaveAs((output+"/figures/"+name+".pdf").c_str());
            canvas.Write();
        }
    }
    out.Close();
    std::cout << "Read " << events << " events; selected " << selected << '\n';
    for (int s = 0; s < 5; ++s) std::cout << "sampleType " << s << ": " << eventCounts[s] << '\n';
    for (int s = 0; s < NSpecies; ++s) std::cout << speciesNames[s] << ": " << total[s] << " eligible PFPs\n";
}

