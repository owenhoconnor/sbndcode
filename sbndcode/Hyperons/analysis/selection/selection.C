#include <TFile.h>
#include <TTree.h>

#include <iostream>
#include <fstream>
#include <iomanip>
#include <array>
#include <string>
#include <cstdlib>
#include <cmath>
#include <stdexcept>

void selection()
{
    // ============================================================
    // Input and output paths
    // ============================================================

    const char* sbndData = std::getenv("SBND_DATA");

    if (!sbndData) {
        throw std::runtime_error("SBND_DATA is not set.");
    }

    const std::string baseDir =
        std::string(sbndData) + "/hyperons/dev/";

    const std::string inputFilename =
        baseDir + "preselection/preselection_output.root";

    const std::string outputFilename =
        baseDir + "selection/selection_output.root";

    const std::string csvFilename =
        baseDir + "selection/selection.csv";

    // ============================================================
    // Open input tree
    // ============================================================

    TFile* inputFile = TFile::Open(inputFilename.c_str(), "READ");

    if (!inputFile || inputFile->IsZombie()) {
        throw std::runtime_error("Could not open input file.");
    }

    TTree* tree = nullptr;
    inputFile->GetObject("tree", tree);

    if (!tree) {
        throw std::runtime_error("Could not find input tree.");
    }

    // ============================================================
    // Branch addresses
    // ============================================================

    Int_t sampleType = -1;
    Int_t nTracks = 0;
    Int_t nShowers = 0;

    Float_t eventWeight = 1.0;

    if (tree->SetBranchAddress("sampleType", &sampleType) < 0 ||
        tree->SetBranchAddress("nTracks", &nTracks) < 0 ||
        tree->SetBranchAddress("nShowers", &nShowers) < 0 ||
        tree->SetBranchAddress("eventWeight", &eventWeight) < 0) {

        throw std::runtime_error(
            "Could not bind required selection branches."
        );
    }

    // ============================================================
    // Selection configuration
    // ============================================================

    const int requiredTracks = 3;
    const int requiredShowers = 1;

    constexpr int nCategories = 5;
    constexpr int nStages = 3;

    const std::array<std::string, nCategories> categoryNames = {
        "Signal",
        "Hyperon",
        "Beam",
        "Dirt",
        "Cosmic"
    };

    const std::array<std::string, nStages> stageNames = {
        "Preselected",
        "Exactly 3 tracks",
        "Exactly 1 shower"
    };

    enum SelectionStage {
        kInitial = 0,
        kTracks,
        kShowers
    };

    // ============================================================
    // Cutflow counters
    // ============================================================

    struct EventCount {
        Long64_t raw = 0;
        double sumW = 0.0;
        double sumW2 = 0.0;

        void Fill(double weight)
        {
            ++raw;
            sumW += weight;
            sumW2 += weight * weight;
        }
    };

    std::array<
        std::array<EventCount, nCategories>,
        nStages
    > counts{};

    Long64_t invalidEvents = 0;

    // ============================================================
    // Create output tree
    // ============================================================

    TFile* outputFile = TFile::Open(
        outputFilename.c_str(), "RECREATE"
    );

    if (!outputFile || outputFile->IsZombie()) {
        throw std::runtime_error("Could not create output file.");
    }

    outputFile->cd();

    // Preserve all original branches
    TTree* outputTree = tree->CloneTree(0);

    // ============================================================
    // Event loop
    // ============================================================

    const Long64_t nEntries = tree->GetEntries();

    std::cout << "Input entries: " << nEntries << std::endl;

    for (Long64_t iEntry = 0; iEntry < nEntries; ++iEntry) {

        if (iEntry % 10000 == 0) {
            std::cout << "Processing event "
                      << iEntry << " / " << nEntries
                      << std::endl;
        }

        if (tree->GetEntry(iEntry) <= 0) {
            ++invalidEvents;
            continue;
        }

        // Validate category and weight
        if (sampleType < 0 || sampleType >= nCategories ||
            !std::isfinite(eventWeight) || eventWeight < 0.0) {

            ++invalidEvents;
            continue;
        }

        // Initial preselected events
        counts[kInitial][sampleType].Fill(eventWeight);

        // Track multiplicity cut
        if (nTracks != requiredTracks) {
            continue;
        }

        counts[kTracks][sampleType].Fill(eventWeight);

        // Shower multiplicity cut
        if (nShowers != requiredShowers) {
            continue;
        }

        counts[kShowers][sampleType].Fill(eventWeight);

        // Write surviving event
        outputTree->Fill();
    }

    // ============================================================
    // Calculate selection metrics
    // ============================================================

    auto percentage = [](double numerator, double denominator) {
        return denominator > 0.0
            ? 100.0 * numerator / denominator
            : 0.0;
    };

    auto background = [&](int stage) {

        double total = 0.0;

        for (int iCat = 1; iCat < nCategories; ++iCat) {
            total += counts[stage][iCat].sumW;
        }

        return total;
    };

    const double initialSignal = counts[kInitial][0].sumW;
    const double initialBackground = background(kInitial);

    // ============================================================
    // Write CSV cutflow
    // ============================================================

    std::ofstream csv(csvFilename);

    if (!csv.is_open()) {
        throw std::runtime_error("Could not create CSV file.");
    }

    csv << "Stage,"
        << "Signal,Hyperon,Beam,Dirt,Cosmic,"
        << "Cut Efficiency (%),"
        << "Selection Efficiency (%),"
        << "Purity (%),"
        << "Cut Background Rejection (%),"
        << "Selection Background Rejection (%)\n";

    csv << std::fixed << std::setprecision(6);

    for (int iStage = 0; iStage < nStages; ++iStage) {

        const double signal = counts[iStage][0].sumW;
        const double bkg = background(iStage);

        const int previousStage =
            (iStage == kInitial) ? kInitial : iStage - 1;

        const double previousSignal =
            counts[previousStage][0].sumW;

        const double previousBackground =
            background(previousStage);

        const double cutEfficiency =
            percentage(signal, previousSignal);

        const double selectionEfficiency =
            percentage(signal, initialSignal);

        const double purity =
            percentage(signal, signal + bkg);

        const double cutBkgRejection =
            percentage(previousBackground - bkg,
                       previousBackground);

        const double selectionBkgRejection =
            percentage(initialBackground - bkg,
                       initialBackground);

        csv << stageNames[iStage];

        for (int iCat = 0; iCat < nCategories; ++iCat) {
            csv << "," << counts[iStage][iCat].sumW;
        }

        csv << "," << cutEfficiency
            << "," << selectionEfficiency
            << "," << purity
            << "," << cutBkgRejection
            << "," << selectionBkgRejection
            << "\n";
    }

    csv.close();

    // ============================================================
    // Print detailed cutflow
    // ============================================================

    std::cout << "\n========== Selection Cutflow ==========\n";

    for (int iStage = 0; iStage < nStages; ++iStage) {

        std::cout << "\n" << stageNames[iStage] << "\n";

        std::cout << std::left
                  << std::setw(12) << "Category"
                  << std::setw(15) << "Raw"
                  << std::setw(18) << "Weighted"
                  << std::setw(18) << "MC Stat. Error"
                  << "\n";

        for (int iCat = 0; iCat < nCategories; ++iCat) {

            const EventCount& count = counts[iStage][iCat];

            std::cout << std::left
                      << std::setw(12) << categoryNames[iCat]
                      << std::setw(15) << count.raw
                      << std::setw(18) << count.sumW
                      << std::setw(18) << std::sqrt(count.sumW2)
                      << "\n";
        }
    }

    // ============================================================
    // Validate and save output
    // ============================================================

    Long64_t expectedEntries = 0;

    for (int iCat = 0; iCat < nCategories; ++iCat) {
        expectedEntries += counts[kShowers][iCat].raw;
    }

    const Long64_t outputEntries = outputTree->GetEntries();

    std::cout << "\n========== Output Validation ==========\n";

    std::cout << "Input entries:    " << nEntries << "\n";
    std::cout << "Invalid events:   " << invalidEvents << "\n";
    std::cout << "Expected entries: " << expectedEntries << "\n";
    std::cout << "Output entries:   " << outputEntries << "\n";

    if (outputEntries != expectedEntries) {
        throw std::runtime_error("Output entry count mismatch.");
    }

    outputFile->cd();
    outputTree->Write();

    outputFile->Close();
    inputFile->Close();

    std::cout << "\nROOT output: " << outputFilename << "\n";
    std::cout << "CSV output:  " << csvFilename << "\n";
}