#define backgroundPlots_cxx

#include "backgroundPlots.h"

#include <TH1F.h>
#include <TH1I.h>
#include <TH2I.h>
#include <THStack.h>

#include <TCanvas.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <TLine.h>
#include "SBNDStyle.h"

// ============================================================================
// EVENT TYPE DEFINITIONS
// ============================================================================

const std::array<std::string, 5> eventTypeLabels = {
    "Sigma0 Signal",
    "Other Hyperons",
    "Beam Background",
    "Dirt",
    "Cosmic"
};


// ============================================================================
// INTERACTION MODE DEFINITIONS
// ============================================================================

// MCNeutrino::Mode() can run from -1 (unknown) to 13.
//
// Array index:
//   0 -> mode -1
//   1 -> mode  0
//   ...
//  14 -> mode 13

constexpr int kMinMode = -1;
constexpr int kMaxMode = 13;
constexpr int kNModeCategories = kMaxMode - kMinMode + 1;

constexpr int kCosmicModeStack = kNModeCategories;
constexpr int kSignalModeStack = kNModeCategories + 1;
constexpr int kDirtModeStack = kNModeCategories + 2;
constexpr int kNModeStackCategories = kNModeCategories + 3;

const int nPlotCategories = 3; // signal v combined bkg, signal v other hyperons, beam bkg v cosmic v dirt
const int nHypTypes = 2; // signal & other hyperons
const int nBkgTypes = 3; // beam bkg & dirt, cosmics

const std::array<
    std::string,
    kNModeCategories+3
> modeLabels = {

    "Unknown",       // -1
    "QE",            //  0
    "RES",           //  1
    "DIS",           //  2
    "Coh",           //  3
    "Coh Elastic",   //  4
    "e Scatter",     //  5
    "IMD Annih",     //  6
    "Inverse Beta",  //  7
    "Glashow Res",   //  8
    "AMNuGamma",     //  9
    "MEC",           // 10
    "Diffractive",   // 11
    "EM",            // 12
    "Weak Mix",       // 13
};


int ModeToArrayIndex(const int mode)
{
    if (
        mode < kMinMode ||
        mode > kMaxMode
    ) {
        return -1;
    }

    return mode - kMinMode;
}


// ============================================================================
// TOPOLOGY DEFINITIONS
// ============================================================================

enum Topology {

    kCC0Pi0P = 0,
    kCC0Pi1P,
    kCC0Pi2PlusP,

    kCC1Pi0,
    kCC1PiPlus,
    kCC1PiMinus,
    kCCMultiPi,
    kCCStrange,

    kNC0Pi0P,
    kNC0Pi1P,
    kNC0Pi2PlusP,

    kNC1Pi0,
    kNC1PiPlus,
    kNC1PiMinus,
    kNCMultiPi,
    kNCStrange,

    kOther,
    kTrueSignal,
    kCosmic,

    kNTopologies
};


const std::array<
    std::string,
    kNTopologies
> topologyLabels = {

    "CC 0#pi, 0p",
    "CC 0#pi, 1p",
    "CC 0#pi, #geq2p",

    "CC 1#pi^{0}",
    "CC 1#pi^{+}",
    "CC 1#pi^{-}",
    "CC multi-#pi",
    "CC strange",

    "NC 0#pi, 0p",
    "NC 0#pi, 1p",
    "NC 0#pi, #geq2p",

    "NC 1#pi^{0}",
    "NC 1#pi^{+}",
    "NC 1#pi^{-}",
    "NC multi-#pi",
    "NC strange",

    "Other",
    "True #Sigma^{0} Signal",
    "Cosmic"
};

// ============================================================================
// TMVA Input Definitions
// ============================================================================

/*const int nVars = 44;

const std::array<std::string, nVars> inputVars = {
    "track1Length",
    "track2Length",
    "track3Length",
    "shower1Length",
    "track1StartPosX",
    "track1StartPosY",
    "track1StartPosZ",
    "track2StartPosX",
    "track2StartPosY",
    "track2StartPosZ",
    "track3StartPosX",
    "track3StartPosY",
    "track3StartPosZ",
    "shower1StartPosX",
    "shower1StartPosY",
    "shower1StartPosZ",
    "track1StartDirX",
    "track1StartDirY",
    "track1StartDirZ",
    "track2StartDirX",
    "track2StartDirY",
    "track2StartDirZ",
    "track3StartDirX",
    "track3StartDirY",
    "track3StartDirZ",
    "shower1DirX",
    "shower1DirY",
    "shower1DirZ",
    "track1DistRecoVtx",
    "track2DistRecoVtx",
    "track3DistRecoVtx",
    "shower1DistRecoVtx",
    "track1Track2Angle",
    "track1Track3Angle",
    "track2Track3Angle",
    "track1Shower1Angle",
    "track2Shower1Angle",
    "track3Shower1Angle",
    "track1Track2Dist",
    "track1Track3Dist",
    "track2Track3Dist",
    "track1Shower1Dist",
    "track2Shower1Dist",
    "track3Shower1Dist"
}; */



// ============================================================================
// STRANGE-PARTICLE IDENTIFICATION
// ============================================================================

bool IsStrangeHadron(const int pdg)
{
    const int absPDG = std::abs(pdg);

    switch (absPDG) {

        // Kaons
        case 130:
        case 310:
        case 311:
        case 321:

        // Hyperons
        case 3122:
        case 3112:
        case 3212:
        case 3222:
        case 3312:
        case 3322:
        case 3334:

            return true;

        default:

            return false;
    }
}


// ============================================================================
// CLASSIFY FINAL-STATE TOPOLOGY
// ============================================================================

int ClassifyTopology(
    const bool isCosmic,
    const bool isSignal,
    const int ccnc,
    const std::vector<int>& truePDGs
)
{
    int nProtons = 0;
    int nPiPlus = 0;
    int nPiMinus = 0;
    int nPiZero = 0;

    bool hasStrangeHadron = false;

    if(isCosmic){
        return kCosmic;
    }

    if(isSignal){
        return kTrueSignal;
    }


    for (const int pdg : truePDGs)
    {
        switch (pdg) {

            case 2212:

                ++nProtons;
                break;

            case 211:

                ++nPiPlus;
                break;

            case -211:

                ++nPiMinus;
                break;

            case 111:

                ++nPiZero;
                break;

            default:

                break;
        }


        if (IsStrangeHadron(pdg)) {
            hasStrangeHadron = true;
        }
    }

    const int nChargedPions = nPiPlus + nPiMinus;
    const int nPions = nChargedPions + nPiZero;

    // ------------------------------------------------------------------------
    // CC
    // ------------------------------------------------------------------------

    if (ccnc == 0)
    {
        if (hasStrangeHadron) {
            return kCCStrange;
        }

        if (nPions == 0)
        {
            if (nProtons == 0) {
                return kCC0Pi0P;
            }

            if (nProtons == 1) {
                return kCC0Pi1P;
            }

            return kCC0Pi2PlusP;
        }

        if (
            nPiZero == 1 &&
            nChargedPions == 0
        ) {
            return kCC1Pi0;
        }


        if (
            nPiPlus == 1 &&
            nPiMinus == 0 &&
            nPiZero == 0
        ) {
            return kCC1PiPlus;
        }

        if (
            nPiMinus == 1 &&
            nPiPlus == 0 &&
            nPiZero == 0
        ) {
            return kCC1PiMinus;
        }

        return kCCMultiPi;
    }


    // ------------------------------------------------------------------------
    // NC
    // ------------------------------------------------------------------------

    if (ccnc == 1)
    {
        if (hasStrangeHadron) {
            return kNCStrange;
        }

        if (nPions == 0)
        {
            if (nProtons == 0) {
                return kNC0Pi0P;
            }

            if (nProtons == 1) {
                return kNC0Pi1P;
            }

            return kNC0Pi2PlusP;
        }


        if (
            nPiZero == 1 &&
            nChargedPions == 0
        ) {
            return kNC1Pi0;
        }

        if (
            nPiPlus == 1 &&
            nPiMinus == 0 &&
            nPiZero == 0
        ) {
            return kNC1PiPlus;
        }

        if (
            nPiMinus == 1 &&
            nPiPlus == 0 &&
            nPiZero == 0
        ) {
            return kNC1PiMinus;
        }


        return kNCMultiPi;
    }

    return kOther;
}

// ============================================================================
// PRIMARY PARTICLES BELONGING TO ONE MCTRUTH
// ============================================================================

struct InteractionParticles {
    std::vector<int> pdg;
    std::vector<float> p;
};


InteractionParticles GetPrimaryInteractionParticles(
    const int truthIdx,
    const std::vector<int>& pdgs,
    const std::vector<float>& momenta,

    const std::vector<int>& mcTruthIndices,
    const std::vector<int>& generations
)
{
    InteractionParticles particles;

    const size_t n =
        std::min(
            {
                pdgs.size(),
                momenta.size(),
                mcTruthIndices.size(),
                generations.size()
            }
        );

    for (size_t i = 0; i < n; ++i)
    {
        // Particle must belong to our selected neutrino interaction.

        if (mcTruthIndices.at(i) != truthIdx){
            continue;
        }

        // generation == 0 means interaction primary.
        // Decay products NOT included when defining final-state topology.

        if (generations.at(i) != 0) {
            continue;
        }

        particles.pdg.push_back(
            pdgs.at(i)
        );

        particles.p.push_back(
            momenta.at(i)
        );
    }

    return particles;
}


// ============================================================================
// SIMPLE PARTICLE CONTENT SUMMARY
// ============================================================================

struct ParticleSummary {

    int nProtons = 0;
    int nNeutrons = 0;
    int nPions = 0;
    int nPhotons = 0;
    int nStrange = 0;

    float leadingProtonP = -1.0;
    float leadingPionP = -1.0;
    float leadingPhotonP = -1.0;
};


ParticleSummary SummariseParticles(
    const std::vector<int>& pdgs,
    const std::vector<float>& momenta
)
{
    ParticleSummary summary;

    const size_t n = std::min(pdgs.size(), momenta.size());

    for (size_t i = 0; i < n; ++i)
    {
        const int pdg = pdgs.at(i);
        const float p = momenta.at(i);

        // --------------------------------------------------------------------
        // Protons
        // --------------------------------------------------------------------

        if (pdg == 2212)
        {
            ++summary.nProtons;

            if (p > summary.leadingProtonP) {
                summary.leadingProtonP = p;
            }
        }

        // --------------------------------------------------------------------
        // Neutrons
        // --------------------------------------------------------------------

        if (pdg == 2112) {
            ++summary.nNeutrons;
        }

        // --------------------------------------------------------------------
        // Pions
        // --------------------------------------------------------------------

        if (pdg == 211 || pdg == -211 || pdg == 111)
        {
            ++summary.nPions;

            if (
                p > summary.leadingPionP
            ) {
                summary.leadingPionP = p;
            }
        }

        // --------------------------------------------------------------------
        // Photons
        // --------------------------------------------------------------------

        if (pdg == 22)
        {
            ++summary.nPhotons;

            if (
                p > summary.leadingPhotonP
            ) {
                summary.leadingPhotonP = p;
            }
        }

        // --------------------------------------------------------------------
        // Strange particles
        // --------------------------------------------------------------------

        if (IsStrangeHadron(pdg)) {
            ++summary.nStrange;
        }
    }

    return summary;
}

// ============================================================================
// Vertical Line Helper Function
// ============================================================================

void DrawCutLine(TCanvas* canvas, double cutValue)
{
    canvas->cd();
    canvas->Update();

    const double yMin = canvas->GetLogy()
        ? std::pow(10.0, canvas->GetUymin())
        : canvas->GetUymin();

    const double yMax = canvas->GetLogy()
        ? std::pow(10.0, canvas->GetUymax())
        : canvas->GetUymax();

    TLine* line = new TLine(cutValue, yMin, cutValue, yMax);

    line->SetLineColor(kRed + 1);
    line->SetLineStyle(2);
    line->SetLineWidth(4);
    line->Draw("SAME");

    canvas->Modified();
    canvas->Update();
}

// ============================================================================
// MAIN LOOP FUNCTION
// ============================================================================

void backgroundPlots::Loop()
{
    if (fChain == 0) {return;}

    gSystem->mkdir("plots", true);
    gStyle->SetOptStat(0);

    // ========================================================================
    // HISTOGRAMS
    // ========================================================================

    // ------------------------------------------------------------------------
    // NuScore
    // ------------------------------------------------------------------------

    std::array<TH1F*, 5> hNuScoreByType;

    for (int i = 0; i < 5; ++i){
        hNuScoreByType.at(i) = new TH1F(Form("hNuScoreByType_%d", i), "", 100, 0.0, 1.0);
        hNuScoreByType.at(i)->SetDirectory(nullptr);
    }


    // ------------------------------------------------------------------------
    // Barycenter Flash Matching && PFP/Track/Showers Multiplicity
    // ------------------------------------------------------------------------

    std::array<TH1F*, 5> hFlashMatchScoreByType;
    std::array<TH1F*, 5> hFlashTimeByType;
    std::array<TH1F*, 5> hPFPMultiplicityByType;
    std::array<TH1F*, 5> hTrackMultiplicityByType;
    std::array<TH1F*, 5> hShowerMultiplicityByType;
    std::array<TH2F*, 2> hTrackVsShowerMultiplicityByType; // signal v combined bkg

    for (int i = 0; i < 5; ++i){
        hFlashMatchScoreByType.at(i) = new TH1F(Form("hFlashMatchScoreByType_%d", i), "", 100, 0.0, 0.2);
        hFlashMatchScoreByType.at(i)->SetDirectory(nullptr);

        hFlashTimeByType.at(i) = new TH1F(Form("hFlashTimeByType_%d", i), "", 100, 0.0, 3);
        hFlashTimeByType.at(i)->SetDirectory(nullptr);

        hPFPMultiplicityByType.at(i) = new TH1F(Form("hPFPMultiplicityByType_%d", i), "", 20, -0.5, 19.5);
        hPFPMultiplicityByType.at(i)->SetDirectory(nullptr);

        hTrackMultiplicityByType.at(i) = new TH1F(Form("hTrackMultiplicityByType_%d", i), "", 8, -0.5, 7.5);
        hTrackMultiplicityByType.at(i)->SetDirectory(nullptr);

        hShowerMultiplicityByType.at(i) = new TH1F(Form("hShowerMultiplicityByType_%d", i), "", 8, -0.5, 7.5);
        hShowerMultiplicityByType.at(i)->SetDirectory(nullptr);
    }

    // ------------------------------------------------------------------------
    // Track multiplicity vs shower multiplicity 2D histogram (signal v combined bkg)
    // ------------------------------------------------------------------------
    for (int i = 0; i < 2; ++i){
        hTrackVsShowerMultiplicityByType.at(i) = new TH2F(Form("hTrackVsShowerMultiplicityByType_%d", i), "", 8, -0.5, 7.5, 8, -0.5, 7.5);
        hTrackVsShowerMultiplicityByType.at(i)->SetDirectory(nullptr);
    }


    // ------------------------------------------------------------------------
    // CC / NC
    // ------------------------------------------------------------------------

    std::array<TH1F*, 5> hCCNCByType;

    for (int i = 0; i < 5; ++i){
        hCCNCByType.at(i) = new TH1F(Form("hCCNCByType_%d", i), "", 2, -0.5, 1.5);
        hCCNCByType.at(i)->SetDirectory(nullptr);
        hCCNCByType.at(i)->GetXaxis()->SetBinLabel(1, "CC");
        hCCNCByType.at(i)->GetXaxis()->SetBinLabel(2, "NC");
    }

    TH1F* hTrueCCNC = new TH1F("hTrueCCNC", "", 2, -0.5, 1.5);
    hTrueCCNC->SetDirectory(nullptr);
    hTrueCCNC->GetXaxis()->SetBinLabel(1, "CC");
    hTrueCCNC->GetXaxis()->SetBinLabel(2, "NC");

    // ------------------------------------------------------------------------
    // Interaction mode
    // ------------------------------------------------------------------------

    std::array<TH1F*, kNModeCategories> hTrueModeByType;

    for (int i = 0; i < 5; ++i){
        hTrueModeByType.at(i) = new TH1F(Form("hTrueModeByType_%d", i), "", kNModeCategories, -1.5, 13.5);
        hTrueModeByType.at(i)->SetDirectory(nullptr);

        for (int j = 0; j < kNModeCategories; ++j){
            hTrueModeByType.at(i)->GetXaxis()->SetBinLabel(j + 1, modeLabels.at(j).c_str());
        }
    }

    TH1F* hTrueIntMode = new TH1F("hTrueIntMode", "", kNModeCategories, -1.5, 13.5);
    hTrueIntMode->SetDirectory(nullptr);

    for (int i = 0; i < kNModeCategories; ++i){
        hTrueIntMode->GetXaxis()->SetBinLabel(i + 1, modeLabels.at(i).c_str());
    }

    // ------------------------------------------------------------------------
    // MCTruth orgin
    // ------------------------------------------------------------------------

    std::map<int, int> originCounts;

    TH1F* hTrueOrigin = new TH1F("hTrueOrigin", "", 4, -0.5, 4.5);
    hTrueOrigin->SetDirectory(nullptr);
    hTrueOrigin->GetXaxis()->SetBinLabel(2, "Beam Neutrino");
    hTrueOrigin->GetXaxis()->SetBinLabel(3, "Cosmic");

    // ------------------------------------------------------------------------
    // Overall true neutrino energy
    // ------------------------------------------------------------------------

    TH1F* hTrueNuEnergy = new TH1F("hTrueNuEnergy", "", 30, 0.0, 3.0);
    hTrueNuEnergy->SetDirectory(nullptr);

    // ------------------------------------------------------------------------
    // Interaction type
    //
    // InteractionType codes are sparse, so collect counts first and make
    // a compact categorical histogram after the event loop.
    // ------------------------------------------------------------------------

    std::map<int, int> interactionTypeCounts;

    // ------------------------------------------------------------------------
    // Final-state topology counts
    // ------------------------------------------------------------------------

    std::array<
        int,
        kNTopologies
    > topologyCounts{};

    // ------------------------------------------------------------------------
    // Nu E distributions separated by interaction mode
    // ------------------------------------------------------------------------

    std::array<TH1F*, kNModeStackCategories> hNuEnergyByMode;

    for (int i = 0; i < kNModeStackCategories; ++i){
        if(i < kNModeCategories){
            hNuEnergyByMode.at(i) = new TH1F(Form("hNuEnergyMode_%d", i), "", 30, 0.0, 3.0);
        }
        else if(i == kCosmicModeStack){
            hNuEnergyByMode.at(i) = new TH1F("hNuEnergyCosmic", "", 30, 0.0, 3.0);
        }
        else if(i == kSignalModeStack){
            hNuEnergyByMode.at(i) = new TH1F("hNuEnergyTrueSignal", "", 30, 0.0, 3.0);
        }
        else if(i == kDirtModeStack){
            hNuEnergyByMode.at(i) = new TH1F("hNuEnergyDirt", "", 30, 0.0, 3.0);
        }
        hNuEnergyByMode.at(i)->SetDirectory(nullptr);
    }
  

    // ------------------------------------------------------------------------
    // E_nu distributions separated by topology
    // ------------------------------------------------------------------------

    std::array<
        TH1F*,
        kNTopologies
    > hNuEnergyByTopology;

    for (int topology = 0; topology < kNTopologies; ++topology) {
        hNuEnergyByTopology.at(topology) = new TH1F(Form("hNuEnergyTopology_%d", topology), "", 30, 0.0, 3.0);
        hNuEnergyByTopology.at(topology)->SetDirectory(nullptr);
    }

    // ------------------------------------------------------------------------
    // Mode vs topology
    // ------------------------------------------------------------------------

    TH2I* hModeVsTopology = new TH2I("hModeVsTopology", "", kNTopologies, -0.5, kNTopologies - 0.5, kNModeCategories, -1.5, 13.5);
    hModeVsTopology->SetDirectory(nullptr);

    for (int topology = 0; topology < kNTopologies; ++topology) {
        hModeVsTopology->GetXaxis()->SetBinLabel(topology + 1, topologyLabels.at(topology).c_str());
    }

    for (int modeIndex = 0; modeIndex < kNModeCategories; ++modeIndex) {
        hModeVsTopology->GetYaxis()->SetBinLabel(modeIndex + 1, modeLabels.at(modeIndex).c_str());
    }

    // -------------------------------------------------------------------------
    // TMVA input distributions separated by interaction mode
    // -------------------------------------------------------------------------

    std::map<std::string, std::array<TH1F*, kNModeCategories>> varToVarByMode;

   /* for (int i = 0; i < nVars; ++i){
        std::string var = inputVars[i];
        float hLowLim = 0.0;
        float hHighLim = 0.0;
        int nBins = 100;

        // Define different histogram limits for different TMVA variables

        if (var.find("Dir") != std::string::npos){
            hLowLim = -1.5;
            hHighLim = 1.5;
        }

        if (var.find("Angle") != std::string::npos){
            hLowLim = 0;
            hHighLim = 1.0;
        }

        else if (var.find("StartPosX") != std::string::npos || var.find("StartPosY") != std::string::npos){
            hLowLim = -180.0;
            hHighLim = 180.0;
        }

        else if (var.find("StartPosZ") != std::string::npos){
            hLowLim = 5.0;
            hHighLim = 450.0;
        }

        else if (var.find("Length") != std::string::npos){
            hLowLim = 0.0;
            hHighLim = 150.0;
        }

        else if (var.find("Dist") != std::string::npos){
            hLowLim = 0.0;
            hHighLim = 30.0;
        }

        for (int modeIndex = 0; modeIndex < kNModeCategories; ++modeIndex){
            varToVarByMode[var].at(modeIndex) = new TH1F(Form("hVarMode_%d", modeIndex), "", nBins, hLowLim, hHighLim);
            varToVarByMode[var].at(modeIndex)->SetDirectory(nullptr);
        }
    } */

    // ------------------------------------------------------------------------
    // TMVA input distributions separated by topology
    // ------------------------------------------------------------------------

    std::map<std::string, std::array<TH1F*, kNTopologies>> varToVarByTopology;

   /* for (int i = 0; i < nVars; ++i){
        std::string var = inputVars[i];
        float hLowLim = 0.0;
        float hHighLim = 0.0;
        int nBins = 100;

        // Define different histogram limits for different TMVA variables

        if (var.find("Dir") != std::string::npos){
            hLowLim = -1.5;
            hHighLim = 1.5;
        }

        if (var.find("Angle") != std::string::npos){
            hLowLim = 0;
            hHighLim = 1.0;
        }

        else if (var.find("StartPosX") != std::string::npos || var.find("StartPosY") != std::string::npos){
            hLowLim = -180.0;
            hHighLim = 180.0;
        }

        else if (var.find("StartPosZ") != std::string::npos){
            hLowLim = 5.0;
            hHighLim = 450.0;
        }

        else if (var.find("Length") != std::string::npos){
            hLowLim = 0.0;
            hHighLim = 150.0;
        }

        else if (var.find("Dist") != std::string::npos){
            hLowLim = 0.0;
            hHighLim = 30.0;
        }

        for (int topology = 0; topology < kNTopologies; ++topology){
            varToVarByTopology[var].at(topology) = new TH1F(Form("hVarTopology_%d", topology), "", nBins, hLowLim, hHighLim);
            varToVarByTopology[var].at(topology)->SetDirectory(nullptr);
        }
    } */

    // ------------------------------------------------------------------------
    // Final-state multiplicities
    // ------------------------------------------------------------------------

    TH1I* hNProtons = new TH1I("hNProtons", "", 7, -0.5, 6.5);
    TH1I* hNNeutrons = new TH1I("hNNeutrons", "", 7, -0.5, 6.5);
    TH1I* hNPions = new TH1I("hNPions", "", 7, -0.5, 6.5);
    TH1I* hNPhotons =new TH1I("hNPhotons","",7,-0.5,6.5);
    TH1I* hNStrange =new TH1I("hNStrange", "", 5, -0.5, 4.5);

    // ------------------------------------------------------------------------
    // Leading-particle momenta
    // ------------------------------------------------------------------------

    TH1F* hLeadingProtonP = new TH1F("hLeadingProtonP", "", 30, 0.0, 2.0);
    TH1F* hLeadingPionP =new TH1F("hLeadingPionP","", 30, 0.0, 2.0);
    TH1F* hLeadingPhotonP = new TH1F("hLeadingPhotonP", "", 30, 0.0, 1.0);

    // ========================================================================
    // EVENT LOOP
    // ========================================================================

    Long64_t nentries = fChain->GetEntriesFast();
    Long64_t nbytes = 0;
    Long64_t nb = 0;

    int nBadTruthIndices = 0;
    bool isCosmic;
    bool isSignal;

    for (Long64_t jentry = 0;jentry < nentries;++jentry)
    {
        Long64_t ientry = LoadTree(jentry);

        if (ientry < 0) {
            break;
        }

        nb = fChain->GetEntry(jentry);
        nbytes += nb;

        // -------------------------------------------------------------------
        // Slice checking
        // -------------------------------------------------------------------

        //std::cout<<"slice nuScore at highest nuScore index = "<<sliceTrueOrigin->at(nuSliceIdx)<<std::endl;
        const int nuSliceOrigin = sliceTrueOrigin->at(nuSliceIdx);
        const float nuSliceNuScore = sliceNuScore->at(nuSliceIdx);
        const float nuSliceFlashMatchScore = sliceBaryFlashScore->at(nuSliceIdx);
        const float nuSliceFlashTime = sliceBaryFlashTime->at(nuSliceIdx);
        isCosmic = false;
        isSignal = false;

        std::cout<<"got nuslice vars"<<std::endl;
        if (nuSliceOrigin == 2){
            isCosmic = true;
        }

        if (sampleType == 0){
            std::cout<<"event is signal"<<std::endl;
            isSignal = true;
        }
        if (sampleType == 1){
            std::cout<<"event is other hyperon"<<std::endl;
        }
        if (sampleType == 2){
            std::cout<<"event is beam background"<<std::endl;
        }
        if (sampleType == 3){
            std::cout<<"event is dirt"<<std::endl;
        }
        if (sampleType == 4){
            std::cout<<"event is cosmic"<<std::endl;
        }
        if (sampleType<0 || sampleType>4){
            std::cout<<"WARNING: invalid sampleType "<<sampleType<<" in tree entry "<<jentry<<std::endl;
            continue;
        }

        // --------------------------------------------------------------------
        // Sanity checks
        // --------------------------------------------------------------------

        if (
            chosenTruthIdx < 0 ||

            static_cast<size_t>(chosenTruthIdx)
                >= trueIntMode->size() ||

            static_cast<size_t>(chosenTruthIdx)
                >= trueIntType->size() ||

            static_cast<size_t>(chosenTruthIdx)
                >= trueCCNC->size() ||

            static_cast<size_t>(chosenTruthIdx)
                >= trueNuEnergy->size()
        )
        {
            ++nBadTruthIndices;
            std::cout<< "WARNING: invalid chosen MCTruth index "<< chosenTruthIdx<< " in tree entry "<< jentry<< std::endl;
            continue;
        }

        // --------------------------------------------------------------------
        // Interaction-level quantities
        // --------------------------------------------------------------------

        const int intMode = trueIntMode->at(chosenTruthIdx);
        const int intType = trueIntType->at(chosenTruthIdx);
        const int ccnc = trueCCNC->at(chosenTruthIdx);
        const int origin = trueOrigin->at(chosenTruthIdx);
        const float nuEnergy = trueNuEnergy->at(chosenTruthIdx);

       /* std::map<std::string, Float_t> varNameToVar = {
            {"track1Length", track1Length}, {"track2Length", track2Length}, {"track3Length", track3Length}, {"shower1Length", shower1Length},
            {"track1StartPosX", track1StartPosX}, {"track1StartPosY", track1StartPosY}, {"track1StartPosZ", track1StartPosZ},
            {"track2StartPosX", track2StartPosX}, {"track2StartPosY", track2StartPosY}, {"track2StartPosZ", track2StartPosZ},
            {"track3StartPosX", track3StartPosX}, {"track3StartPosY", track3StartPosY}, {"track3StartPosZ", track3StartPosZ},
            {"shower1StartPosX", shower1StartPosX}, {"shower1StartPosY", shower1StartPosY}, {"shower1StartPosZ", shower1StartPosZ},
            {"track1StartDirX", track1StartDirX}, {"track1StartDirY", track1StartDirY}, {"track1StartDirZ", track1StartDirZ},
            {"track2StartDirX", track2StartDirX}, {"track2StartDirY", track2StartDirY}, {"track2StartDirZ", track2StartDirZ},
            {"track3StartDirX", track3StartDirX}, {"track3StartDirY", track3StartDirY}, {"track3StartDirZ", track3StartDirZ},
            {"shower1DirX", shower1DirX}, {"shower1DirY", shower1DirY}, {"shower1DirZ", shower1DirZ},
            {"track1DistRecoVtx", track1DistRecoVtx}, {"track2DistRecoVtx", track2DistRecoVtx}, {"track3DistRecoVtx", track3DistRecoVtx},
            {"shower1DistRecoVtx", shower1DistRecoVtx}, {"track1Track2Angle", track1Track2Angle}, {"track1Track3Angle", track1Track3Angle},
            {"track2Track3Angle", track2Track3Angle}, {"track1Shower1Angle", track1Shower1Angle}, {"track2Shower1Angle", track2Shower1Angle},
            {"track3Shower1Angle", track3Shower1Angle}, {"track1Track2Dist", track1Track2Dist}, {"track1Track3Dist", track1Track3Dist},
            {"track2Track3Dist", track2Track3Dist}, {"track1Shower1Dist", track1Shower1Dist}, {"track2Shower1Dist", track2Shower1Dist},
            {"track3Shower1Dist", track3Shower1Dist}
        };*/

        // ====================================================================
        // SELECT PRIMARY PARTICLES BELONGING TO THIS MCTRUTH
        // ====================================================================

        const InteractionParticles particles =
        GetPrimaryInteractionParticles(
                chosenTruthIdx,
                *truePDG,
                *trueP,
                *trueMCTruthIndex,
                *trueGeneration
            );

        // ====================================================================
        // CLASSIFY EVENT
        // ====================================================================

        const int topology =
            ClassifyTopology(
                isCosmic,
                isSignal,
                ccnc,
                particles.pdg
            );


        const ParticleSummary summary =
            SummariseParticles(
                particles.pdg,
                particles.p
            );


        // ====================================================================
        // FILL HISTOGRAMS
        // ====================================================================

        //if(!isCosmic){

            hTrueCCNC->Fill(ccnc);
            hTrueIntMode->Fill(intMode);
            hTrueOrigin->Fill(nuSliceOrigin);
            hTrueNuEnergy->Fill(nuEnergy);

            ++originCounts[nuSliceOrigin];
            ++interactionTypeCounts[intType];
            ++topologyCounts.at(topology);
        //}

        hNuScoreByType.at(sampleType)->Fill(nuSliceNuScore, eventWeight);
        if(nuSliceFlashMatchScore>0.0000001){hFlashMatchScoreByType.at(sampleType)->Fill(nuSliceFlashMatchScore, eventWeight);}
        hFlashTimeByType.at(sampleType)->Fill(nuSliceFlashTime, eventWeight);
        //hPFPMultiplicityByType.at(sampleType)->Fill(); what to fill with...?
        hTrackMultiplicityByType.at(sampleType)->Fill(nTracks, eventWeight);
        hShowerMultiplicityByType.at(sampleType)->Fill(nShowers, eventWeight);
        hTrueModeByType.at(sampleType)->Fill(intMode);
        hCCNCByType.at(sampleType)->Fill(ccnc);

        // ----------------------------------------------------------------
        // Track multiplicity vs shower multiplicity 2D histogram
        // ----------------------------------------------------------------
        if(sampleType == 0){ // signal or other hyperon sample
            hTrackVsShowerMultiplicityByType.at(0)->Fill(nTracks, nShowers, eventWeight);
        }
        else if(sampleType == 2 || sampleType == 3 || sampleType == 4){ // beam bkg + dirt + cosmic
            hTrackVsShowerMultiplicityByType.at(1)->Fill(nTracks, nShowers, eventWeight);
        }
        //hTrackVsShowerMultiplicity->Fill(nTracks, nShowers, eventWeight);

        // --------------------------------------------------------------------
        // Mode vs E_nu stack
        // --------------------------------------------------------------------

        const int modeIndex = ModeToArrayIndex(intMode);

        if(sampleType == 2){ // background sample, designate interaction mode
            if (modeIndex >= 0)
            {
                hNuEnergyByMode.at(modeIndex)->Fill(nuEnergy);
                hModeVsTopology->Fill(topology, intMode);
            }     
        }

        else if(sampleType == 4){ // cosmic sample, designate as cosmic
            hNuEnergyByMode.at(kCosmicModeStack)->Fill(nuEnergy);
        }
        
        else if(sampleType == 0){ // signal sample, designate as true signal
            hNuEnergyByMode.at(kSignalModeStack)->Fill(nuEnergy);
        }
        else if(sampleType == 3){ // dirt sample, designate as dirt
            hNuEnergyByMode.at(kDirtModeStack)->Fill(nuEnergy);
        }

        std::cout<<"filled mode vs E_nu stack"<<std::endl;

        // --------------------------------------------------------------------
        // Topology vs E_nu stack
        // --------------------------------------------------------------------

        hNuEnergyByTopology.at(topology)->Fill(nuEnergy);

        std::cout<<"filled topology vs E_nu stack"<<std::endl;

        // ---------------------------------------------------------------------
        // Mode/Topology vs TMVA input stack
        // ---------------------------------------------------------------------

       /* for (int i = 0; i < nVars; ++i){
            std::string varName = inputVars[i];
            Float_t var = varNameToVar[varName];

            varToVarByMode[varName].at(modeIndex)->Fill(var);
            varToVarByTopology[varName].at(topology)->Fill(var);
        } */


        // --------------------------------------------------------------------
        // Multiplicity
        // --------------------------------------------------------------------

        hNProtons->Fill(summary.nProtons);
        hNNeutrons->Fill(summary.nNeutrons);
        hNPions->Fill(summary.nPions);
        hNPhotons->Fill(summary.nPhotons);
        hNStrange->Fill(summary.nStrange);

        // --------------------------------------------------------------------
        // Leading momenta
        // --------------------------------------------------------------------

        if (
            summary.leadingProtonP >= 0.0
        ) {
            hLeadingProtonP->Fill(
                summary.leadingProtonP
            );
        }


        if (
            summary.leadingPionP >= 0.0
        ) {
            hLeadingPionP->Fill(
                summary.leadingPionP
            );
        }


        if (
            summary.leadingPhotonP >= 0.0
        ) {
            hLeadingPhotonP->Fill(
                summary.leadingPhotonP
            );
        }

        std::cout<<"filled leading momenta histograms // end of iteration"<<std::endl;
    }

   /* std::cout<<"==========================================================================================="<<std::endl;
    std::cout<< "Finished loop over "<< nentries<< " entries."<< std::endl;
    //std::cout<< "Entries skipped because of bad chosenMCchosenTruthIdx: "<< nBadTruthIndices<< std::endl;
    std::cout<<"# of Events with Unknown MCTruth Origin = "<<originCounts[0]<<std::endl;
    std::cout<<"# of Events with Beam Neutrino MCTruth Origin = "<<originCounts[1]<<std::endl;
    std::cout<<"# of Events with Cosmic MCTruth Origin = "<<originCounts[2]<<std::endl;
    std::cout<<"==========================================================================================="<<std::endl;*/

    // ========================================================================
    // COMMON HISTOGRAM STYLE
    // ========================================================================

    const int fillColour = kAzure + 1;

    // ========================================================================
    // NuScore
    // ========================================================================

    std::array<int, 5> sampleTypeColors = {
        kGreen + 2,
        kTeal + 1,
        kRed + 1,
        kBrown - 1,
        kAzure + 7
    };

    THStack* hsNuScore = new THStack("hsNuScore", "NuScore by Event Type");
    THStack* hsNuScoreHyps = new THStack("hsNuScoreHyps", "NuScore by Event Type: Signal v Other Hyperons");
    THStack* hsNuScoreBkg = new THStack("hsNuScoreBkg", "NuScore by Event Type: Background");
    TLegend* legNuScore = new TLegend(0.75, 0.65, 0.95, 0.90);
    TLegend* legNuScoreHyps = new TLegend(0.75, 0.65, 0.95, 0.90);
    TLegend* legNuScoreBkg = new TLegend(0.75, 0.65, 0.95, 0.90);

    legNuScore->SetBorderSize(0);
    legNuScore->SetFillStyle(0);

    for (int i = 0; i < 5; ++i){
        hNuScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hNuScoreByType.at(i)->SetLineColor(kBlack);
        hsNuScore->Add(hNuScoreByType.at(i));
        legNuScore->AddEntry(hNuScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");
    }

    // 3 different plot categories: (1) signal vs combined background, (2) signal vs other hyperons, (3) beam bkg vs cosmic vs dirt
    // loop over nPlotCategories to I don't have to write everything thrice...

    std::array<THStack*, nPlotCategories> hsNuScoreByCat;
    std::array<TLegend*, nPlotCategories> legNuScoreByCat;
    std::array<THStack*, nPlotCategories> hsTrackMultiplicityByCat;
    std::array<TLegend*, nPlotCategories> legTrackMultiplicityByCat;
    std::array<THStack*, nPlotCategories> hsShowerMultiplicityByCat;
    std::array<TLegend*, nPlotCategories> legShowerMultiplicityByCat;

    for (int iCat = 0; iCat < nPlotCategories; ++iCat)
    {
        if(iCat == 0){continue;}
        
        hsNuScoreByCat.at(iCat) = new THStack(Form("hsNuScore_%d", iCat), "NuScore"); //use Form()
        legNuScoreByCat.at(iCat) = new TLegend(0.75, 0.65, 0.95, 0.90);
        hsTrackMultiplicityByCat.at(iCat) = new THStack(Form("hsTrackMultiplicity_%d", iCat), "Track Multiplicity");
        legTrackMultiplicityByCat.at(iCat) = new TLegend(0.75, 0.65, 0.95, 0.90);
        hsShowerMultiplicityByCat.at(iCat) = new THStack(Form("hsShowerMultiplicity_%d", iCat), "Shower Multiplicity");
        legShowerMultiplicityByCat.at(iCat) = new TLegend(0.75, 0.65, 0.95, 0.90);
        if(iCat == 1){
            for (int i = 0; i < 2; ++i){ // signal + othre hyperons
                hNuScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hNuScoreByType.at(i)->SetLineColor(kBlack);
                hsNuScoreByCat.at(iCat)->Add(hNuScoreByType.at(i));
                legNuScoreByCat.at(iCat)->AddEntry(hNuScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");

                hTrackMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hTrackMultiplicityByType.at(i)->SetLineColor(kBlack);
                hsTrackMultiplicityByCat.at(iCat)->Add(hTrackMultiplicityByType.at(i));
                legTrackMultiplicityByCat.at(iCat)->AddEntry(hTrackMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");
                hShowerMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hShowerMultiplicityByType.at(i)->SetLineColor(kBlack);
                hsShowerMultiplicityByCat.at(iCat)->Add(hShowerMultiplicityByType.at(i));
                legShowerMultiplicityByCat.at(iCat)->AddEntry(hShowerMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");
            }

            TCanvas* cNuScore = new TCanvas("cNuScore", "NuScore", 1600, 1200);
            cNuScore->SetRightMargin(0.05);

            hsNuScoreByCat.at(iCat)->Draw("HIST");
            hsNuScoreByCat.at(iCat)->GetXaxis()->SetTitle("NuScore");
            hsNuScoreByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legNuScoreByCat.at(iCat)->Draw();
            DrawCutLine(cNuScore, 0.48);

            cNuScore->Print(Form("plots/nuScore_%d.png", iCat));

            TCanvas* cTrackMultiplicity = new TCanvas("cTrackMultiplicity", "TrackMultiplicity", 1600, 1200);
            cTrackMultiplicity->SetRightMargin(0.05);
            hsTrackMultiplicityByCat.at(iCat)->Draw("HIST");
            hsTrackMultiplicityByCat.at(iCat)->GetXaxis()->SetTitle("Track Multiplicity");
            hsTrackMultiplicityByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legTrackMultiplicityByCat.at(iCat)->Draw();
            DrawCutLine(cTrackMultiplicity, 2.5);
            DrawCutLine(cTrackMultiplicity, 3.5);
            cTrackMultiplicity->Print(Form("plots/trackMultiplicity_%d.png", iCat));

            TCanvas* cShowerMultiplicity = new TCanvas("cShowerMultiplicity", "ShowerMultiplicity", 1600, 1200);
            cShowerMultiplicity->SetRightMargin(0.05);
            hsShowerMultiplicityByCat.at(iCat)->Draw("HIST");
            hsShowerMultiplicityByCat.at(iCat)->GetXaxis()->SetTitle("Shower Multiplicity");
            hsShowerMultiplicityByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legShowerMultiplicityByCat.at(iCat)->Draw();
            DrawCutLine(cShowerMultiplicity, 0.5);
            DrawCutLine(cShowerMultiplicity, 1.5);
            cShowerMultiplicity->Print(Form("plots/showerMultiplicity_%d.png", iCat));
        }

        if(iCat == 2)
        {
            for (int i = 2; i < 5; ++i) // beam bkg + dirt + cosmic
            {
                hNuScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hNuScoreByType.at(i)->SetLineColor(kBlack);
                hsNuScoreByCat.at(iCat)->Add(hNuScoreByType.at(i));
                legNuScoreByCat.at(iCat)->AddEntry(hNuScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");

                hTrackMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hTrackMultiplicityByType.at(i)->SetLineColor(kBlack);
                hsTrackMultiplicityByCat.at(iCat)->Add(hTrackMultiplicityByType.at(i));
                legTrackMultiplicityByCat.at(iCat)->AddEntry(hTrackMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");

                hShowerMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hShowerMultiplicityByType.at(i)->SetLineColor(kBlack);
                hsShowerMultiplicityByCat.at(iCat)->Add(hShowerMultiplicityByType.at(i));
                legShowerMultiplicityByCat.at(iCat)->AddEntry(hShowerMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");
            } 

            TCanvas* cNuScore = new TCanvas("cNuScore", "NuScore", 1600, 1200);
            cNuScore->SetRightMargin(0.05);

            hsNuScoreByCat.at(iCat)->Draw("HIST");
            hsNuScoreByCat.at(iCat)->GetXaxis()->SetTitle("NuScore");
            hsNuScoreByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legNuScoreByCat.at(iCat)->Draw();
            DrawCutLine(cNuScore, 0.48);

            cNuScore->Print(Form("plots/nuScore_%d.png", iCat));

            TCanvas* cTrackMultiplicity = new TCanvas("cTrackMultiplicity", "TrackMultiplicity", 1600, 1200);
            cTrackMultiplicity->SetRightMargin(0.05);
            hsTrackMultiplicityByCat.at(iCat)->Draw("HIST");
            hsTrackMultiplicityByCat.at(iCat)->GetXaxis()->SetTitle("Track Multiplicity");
            hsTrackMultiplicityByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legTrackMultiplicityByCat.at(iCat)->Draw();
            DrawCutLine(cTrackMultiplicity, 2.5);
            DrawCutLine(cTrackMultiplicity, 3.5);
            cTrackMultiplicity->Print(Form("plots/trackMultiplicity_%d.png", iCat));

            TCanvas* cShowerMultiplicity = new TCanvas("cShowerMultiplicity", "ShowerMultiplicity", 1600, 1200);
            cShowerMultiplicity->SetRightMargin(0.05);
            hsShowerMultiplicityByCat.at(iCat)->Draw("HIST");
            hsShowerMultiplicityByCat.at(iCat)->GetXaxis()->SetTitle("Shower Multiplicity");
            hsShowerMultiplicityByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legShowerMultiplicityByCat.at(iCat)->Draw();
            DrawCutLine(cShowerMultiplicity, 0.5);
            DrawCutLine(cShowerMultiplicity, 1.5);
            cShowerMultiplicity->Print(Form("plots/showerMultiplicity_%d.png", iCat));
        }

    }

    // Track v Shower multiplicity 2D histograms for signal & combined bkg
    gStyle->SetPaintTextFormat(".3g");
    for (int i = 0; i < 2; ++i) // signal vs combined background
    { 
        TCanvas* cTrackVsShowerMultiplicity = new TCanvas("cTrackVsShowerMultiplicity", "TrackVsShowerMultiplicity", 1600, 1200);
        cTrackVsShowerMultiplicity->SetRightMargin(0.05);
        float integral = hTrackVsShowerMultiplicityByType.at(i)->Integral();
        hTrackVsShowerMultiplicityByType.at(i)->Scale(1.0/integral);
        hTrackVsShowerMultiplicityByType.at(i)->Draw("COLZ TEXT");
        hTrackVsShowerMultiplicityByType.at(i)->GetXaxis()->SetTitle("Track Multiplicity");
        hTrackVsShowerMultiplicityByType.at(i)->GetYaxis()->SetTitle("Shower Multiplicity");
        //legTrackVsShowerMultiplicity->Draw();
        cTrackVsShowerMultiplicity->Print(Form("plots/trackVsShowerMultiplicity_%d.png", i));
    }
/*
    for (int i = 0; i < 2; ++i) // signal vs other hyperons -> CREATE VAR FOR nHyperonTypes
    { 

    }

    for (int i = 0; i < 3; ++i) // beam background vs dirt vs cosmics -> CREATE VAR FOR nBkgTypes
    {

    }*/

    TCanvas* cNuScore = new TCanvas("cNuScore", "NuScore", 1600, 1200);
    cNuScore->SetRightMargin(0.05);

    hsNuScore->Draw("HIST");
    hsNuScore->GetXaxis()->SetTitle("NuScore");
    hsNuScore->GetYaxis()->SetTitle("Interactions");
    legNuScore->Draw();

    cNuScore->Print("plots/nuScore.png");

    // ========================================================================
    // Barycenter Flash Match Score
    // ========================================================================

    THStack* hsFlashMatchScore = new THStack("hsFlashMatchScore", "Barycenter Flash Match Score by Event Type");
    TLegend* legFlashMatchScore = new TLegend(0.75, 0.65, 0.95, 0.90);
    legFlashMatchScore->SetBorderSize(0);
    legFlashMatchScore->SetFillStyle(0);
    THStack* hsFlashTime = new THStack("hsFlashTime", "Barycenter Flash Time by Event Type");
    TLegend* legFlashTime = new TLegend(0.75, 0.65, 0.95, 0.90);
    legFlashTime->SetBorderSize(0);
    legFlashTime->SetFillStyle(0);

    std::array<THStack*, nPlotCategories> hsFlashMatchScoreByCat;
    std::array<TLegend*, nPlotCategories> legFlashMatchScoreByCat;
    std::array<THStack*, nPlotCategories> hsFlashTimeByCat;
    std::array<TLegend*, nPlotCategories> legFlashTimeByCat;

    for (int iCat = 0; iCat < nPlotCategories; ++iCat)
    {
        if(iCat == 0){continue;}
        
        hsFlashMatchScoreByCat.at(iCat) = new THStack(Form("hsFlashMatchScore_%d", iCat), "Barycenter Flash Match Score"); //use Form()
        legFlashMatchScoreByCat.at(iCat) = new TLegend(0.75, 0.65, 0.95, 0.90);
        hsFlashTimeByCat.at(iCat) = new THStack(Form("hsFlashTime_%d", iCat), "Barycenter Flash Time");
        legFlashTimeByCat.at(iCat) = new TLegend(0.75, 0.65, 0.95, 0.90);
        if(iCat == 1){
            for (int i = 0; i < 2; ++i){
                hFlashMatchScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hFlashMatchScoreByType.at(i)->SetLineColor(kBlack);
                hFlashTimeByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hFlashTimeByType.at(i)->SetLineColor(kBlack);
                hsFlashMatchScoreByCat.at(iCat)->Add(hFlashMatchScoreByType.at(i));
                hsFlashTimeByCat.at(iCat)->Add(hFlashTimeByType.at(i));
                legFlashMatchScoreByCat.at(iCat)->AddEntry(hFlashMatchScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");
                legFlashTimeByCat.at(iCat)->AddEntry(hFlashTimeByType.at(i), eventTypeLabels.at(i).c_str(), "f");
            }

            TCanvas* cFlashMatchScore = new TCanvas("cFlashMatchScore", "FlashMatchScore", 1600, 1200);
            cFlashMatchScore->SetRightMargin(0.05);

            hsFlashMatchScoreByCat.at(iCat)->Draw("HIST");
            hsFlashMatchScoreByCat.at(iCat)->GetXaxis()->SetTitle("FlashMatchScore");
            hsFlashMatchScoreByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legFlashMatchScoreByCat.at(iCat)->Draw();
            DrawCutLine(cFlashMatchScore, 0.04);

            cFlashMatchScore->Print(Form("plots/FlashMatchScore_%d.png", iCat));

            TCanvas* cFlashTime = new TCanvas("cFlashTime", "FlashTime", 1600, 1200);
            cFlashTime->SetRightMargin(0.05);

            hsFlashTimeByCat.at(iCat)->Draw("HIST");
            hsFlashTimeByCat.at(iCat)->GetXaxis()->SetTitle("FlashTime");
            hsFlashTimeByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legFlashTimeByCat.at(iCat)->Draw();
            DrawCutLine(cFlashTime, 1.75);

            cFlashTime->Print(Form("plots/FlashTime_%d.png", iCat));
        }

        if(iCat == 2)
        {
            for (int i = 2; i < 5; ++i)
            {
                hFlashMatchScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hFlashMatchScoreByType.at(i)->SetLineColor(kBlack);
                hsFlashMatchScoreByCat.at(iCat)->Add(hFlashMatchScoreByType.at(i));
                legFlashMatchScoreByCat.at(iCat)->AddEntry(hFlashMatchScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");

                hFlashTimeByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
                hFlashTimeByType.at(i)->SetLineColor(kBlack);
                hsFlashTimeByCat.at(iCat)->Add(hFlashTimeByType.at(i));
                legFlashTimeByCat.at(iCat)->AddEntry(hFlashTimeByType.at(i), eventTypeLabels.at(i).c_str(), "f");
            } 

            TCanvas* cFlashMatchScore = new TCanvas("cFlashMatchScore", "FlashMatchScore", 1600, 1200);
            cFlashMatchScore->SetRightMargin(0.05);

            hsFlashMatchScoreByCat.at(iCat)->Draw("HIST");
            hsFlashMatchScoreByCat.at(iCat)->GetXaxis()->SetTitle("FlashMatchScore");
            hsFlashMatchScoreByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legFlashMatchScoreByCat.at(iCat)->Draw();
            DrawCutLine(cFlashMatchScore, 0.04);

            cFlashMatchScore->Print(Form("plots/FlashMatchScore_%d.png", iCat));

            TCanvas* cFlashTime = new TCanvas("cFlashTime", "FlashTime", 1600, 1200);
            cFlashTime->SetRightMargin(0.05);
            hsFlashTimeByCat.at(iCat)->Draw("HIST");
            hsFlashTimeByCat.at(iCat)->GetXaxis()->SetTitle("FlashTime");
            hsFlashTimeByCat.at(iCat)->GetYaxis()->SetTitle("Interactions");
            legFlashTimeByCat.at(iCat)->Draw();
            DrawCutLine(cFlashTime, 1.75);

            cFlashTime->Print(Form("plots/FlashTime_%d.png", iCat));
        }

    }

    // ========================================================================
    // PFP Multiplicity
    // ========================================================================

    THStack* hsPFPMultiplicity = new THStack("hsPFPMultiplicity", "PFP Multiplicity by Event Type");
    TLegend* legPFPMultiplicity = new TLegend(0.75, 0.65, 0.95, 0.90);
    legPFPMultiplicity->SetBorderSize(0);
    legPFPMultiplicity->SetFillStyle(0);

    // ========================================================================
    // Track Multiplicity
    // ========================================================================

    THStack* hsTrackMultiplicity = new THStack("hsTrackMultiplicity", "Track Multiplicity by Event Type");
    TLegend* legTrackMultiplicity = new TLegend(0.75, 0.65, 0.95, 0.90);
    legTrackMultiplicity->SetBorderSize(0);
    legTrackMultiplicity->SetFillStyle(0);

    // ========================================================================
    // Shower multiplicity
    // ========================================================================

    THStack* hsShowerMultiplicity = new THStack("hsShowerMultiplicity", "Shower Multiplicity by Event Type");
    TLegend* legShowerMultiplicity = new TLegend(0.75, 0.65, 0.95, 0.90);
    legShowerMultiplicity->SetBorderSize(0);
    legShowerMultiplicity->SetFillStyle(0);

    for (int i = 0; i < 5; ++i){
        hFlashMatchScoreByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hFlashMatchScoreByType.at(i)->SetLineColor(kBlack);
        hsFlashMatchScore->Add(hFlashMatchScoreByType.at(i));
        legFlashMatchScore->AddEntry(hFlashMatchScoreByType.at(i), eventTypeLabels.at(i).c_str(), "f");

        hFlashTimeByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hFlashTimeByType.at(i)->SetLineColor(kBlack);
        hsFlashTime->Add(hFlashTimeByType.at(i));
        legFlashTime->AddEntry(hFlashTimeByType.at(i), eventTypeLabels.at(i).c_str(), "f");

        hPFPMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hPFPMultiplicityByType.at(i)->SetLineColor(kBlack);
        hsPFPMultiplicity->Add(hPFPMultiplicityByType.at(i));
        legPFPMultiplicity->AddEntry(hPFPMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");

        hTrackMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hTrackMultiplicityByType.at(i)->SetLineColor(kBlack);
        hsTrackMultiplicity->Add(hTrackMultiplicityByType.at(i));
        legTrackMultiplicity->AddEntry(hTrackMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");

        hShowerMultiplicityByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hShowerMultiplicityByType.at(i)->SetLineColor(kBlack);
        hsShowerMultiplicity->Add(hShowerMultiplicityByType.at(i));
        legShowerMultiplicity->AddEntry(hShowerMultiplicityByType.at(i), eventTypeLabels.at(i).c_str(), "f");
    }

    TCanvas* cFlashMatchScore = new TCanvas("cFlashMatchScore", "Barycenter Flash Match Score", 1600, 1200);
    cFlashMatchScore->SetRightMargin(0.05);

    hsFlashMatchScore->Draw("HIST");
    hsFlashMatchScore->GetXaxis()->SetTitle("Barycenter Flash Match Score");
    hsFlashMatchScore->GetYaxis()->SetTitle("Interactions");
    legFlashMatchScore->Draw();
    cFlashMatchScore->Print("plots/flashMatchScore.png");

    TCanvas* cFlashTime = new TCanvas("cFlashTime", "Barycenter Flash Time", 1600, 1200);
    cFlashTime->SetRightMargin(0.05);

    hsFlashTime->Draw("HIST");
    hsFlashTime->GetXaxis()->SetTitle("Barycenter Flash Time");
    hsFlashTime->GetYaxis()->SetTitle("Interactions");
    legFlashTime->Draw();
    cFlashTime->Print("plots/flashTime.png");

    TCanvas* cPFPMultiplicity = new TCanvas("cPFPMultiplicity", "PFP Multiplicity", 1600, 1200);
    cPFPMultiplicity->SetRightMargin(0.05);
    hsPFPMultiplicity->Draw("HIST");
    hsPFPMultiplicity->GetXaxis()->SetTitle("PFP Multiplicity");
    hsPFPMultiplicity->GetYaxis()->SetTitle("Interactions");
    legPFPMultiplicity->Draw();
    cPFPMultiplicity->Print("plots/pfpMultiplicity.png");

    TCanvas* cTrackMultiplicity = new TCanvas("cTrackMultiplicity", "Track Multiplicity", 1600, 1200);
    cTrackMultiplicity->SetRightMargin(0.05);
    hsTrackMultiplicity->Draw("HIST");
    hsTrackMultiplicity->GetXaxis()->SetTitle("Track Multiplicity");
    hsTrackMultiplicity->GetYaxis()->SetTitle("Interactions");
    legTrackMultiplicity->Draw();
    cTrackMultiplicity->Print("plots/trackMultiplicity.png");

    TCanvas* cShowerMultiplicity = new TCanvas("cShowerMultiplicity", "Shower Multiplicity", 1600, 1200);
    cShowerMultiplicity->SetRightMargin(0.05);
    hsShowerMultiplicity->Draw("HIST");
    hsShowerMultiplicity->GetXaxis()->SetTitle("Shower Multiplicity");
    hsShowerMultiplicity->GetYaxis()->SetTitle("Interactions");
    legShowerMultiplicity->Draw();
    cShowerMultiplicity->Print("plots/showerMultiplicity.png");


    // ========================================================================
    // 1. CC / NC
    // ========================================================================

    THStack* hsCCNC = new THStack("hsCCNC", "CC / NC by Event Type");
    TLegend* legCCNC = new TLegend(0.75, 0.65, 0.95, 0.90);

    legCCNC->SetBorderSize(0);
    legCCNC->SetFillStyle(0);

    for (int i = 0; i < 5; ++i){
        hCCNCByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hCCNCByType.at(i)->SetLineColor(kBlack);
        hsCCNC->Add(hCCNCByType.at(i));
        legCCNC->AddEntry(hCCNCByType.at(i), eventTypeLabels.at(i).c_str(), "f");
    }

    TCanvas* cCCNCStack = new TCanvas("cCCNCStack", "CC / NC", 1600, 1200);
    cCCNCStack->SetRightMargin(0.05);

    hsCCNC->Draw("HIST");
    hsCCNC->GetXaxis()->SetTitle("Interaction Current");
    hsCCNC->GetYaxis()->SetTitle("Interactions");
    legCCNC->Draw();
    cCCNCStack->Print("plots/ccncStack.png");

    // (old)

    TCanvas* cCCNC = new TCanvas("cCCNC", "True CCNC", 1600, 1200);

    hTrueCCNC->GetXaxis()->SetTitle("Interaction Current");
    hTrueCCNC->GetYaxis()->SetTitle("Interactions");
    hTrueCCNC->SetMinimum(0.0);
    hTrueCCNC->SetFillColorAlpha(fillColour, 0.7);
    hTrueCCNC->SetLineColor(kBlack);
    hTrueCCNC->SetLineWidth(2);
    hTrueCCNC->Draw("HIST TEXT0");
    cCCNC->Print("plots/trueBeamCCNC_new.png");

    // ========================================================================
    // 2. INTERACTION MODE DISTRIBUTION
    // ========================================================================

    THStack* hsMode = new THStack("hsMode", "Interaction Mode by Event Type");
    TLegend* legModeStack = new TLegend(0.75, 0.65, 0.95, 0.90);

    legModeStack->SetBorderSize(0);
    legModeStack->SetFillStyle(0);

    for (int i = 0; i < 5; ++i){
        hTrueModeByType.at(i)->SetFillColorAlpha(sampleTypeColors.at(i), 0.75);
        hTrueModeByType.at(i)->SetLineColor(kBlack);
        hsMode->Add(hTrueModeByType.at(i));
        legModeStack->AddEntry(hTrueModeByType.at(i), eventTypeLabels.at(i).c_str(), "f");
    }

    TCanvas* cModeStack = new TCanvas("cModeStack", "Interaction Mode", 1800, 1200);
    cModeStack->SetRightMargin(0.05);

    hsMode->Draw("HIST");
    hsMode->GetXaxis()->SetTitle("Interaction Mode");
    hsMode->GetYaxis()->SetTitle("Interactions");
    legModeStack->Draw();
    cModeStack->Print("plots/trueBeamIntModeStack.png");

    TCanvas* cMode = new TCanvas("cMode", "True Interaction Mode", 1800, 1200);

    cMode->SetBottomMargin(0.20);

    hTrueIntMode->GetXaxis()->SetTitle("Interaction Mode");
    hTrueIntMode->GetYaxis()->SetTitle("Interactions");
    hTrueIntMode->SetFillColorAlpha(fillColour,0.7);
    hTrueIntMode->SetLineColor(kBlack);
    hTrueIntMode->SetLineWidth(2);
    hTrueIntMode->LabelsOption("v","X");
    hTrueIntMode->Draw("HIST TEXT0");
    cMode->Print("plots/trueBeamIntMode.png");

    // ========================================================================
    // 3. INTERACTION TYPE DISTRIBUTION
    // ========================================================================

    TH1I* hTrueIntType = new TH1I("hTrueIntType", "", static_cast<int>(interactionTypeCounts.size()), 0.0, static_cast<double>(interactionTypeCounts.size()));
    int intTypeBin = 1;

    for (const auto& entry : interactionTypeCounts)
    {
        hTrueIntType->SetBinContent(intTypeBin, entry.second);
        hTrueIntType->GetXaxis()->SetBinLabel(intTypeBin, std::to_string(entry.first).c_str());
        ++intTypeBin;
    }

    TCanvas* cIntType = new TCanvas("cIntType", "Interaction Type", 1800, 1200);
    cIntType->SetBottomMargin(0.20);

    hTrueIntType->GetXaxis()->SetTitle("Interaction Type Code");
    hTrueIntType->GetYaxis()->SetTitle("Interactions");
    hTrueIntType->SetFillColorAlpha(fillColour, 0.7);
    hTrueIntType->SetLineColor(kBlack);
    hTrueIntType->LabelsOption("v","X");
    hTrueIntType->Draw("HIST TEXT0");
    cIntType->Print("plots/trueBeamIntType.png");

    // ========================================================================
    // 4. MCTRUTH ORIGIN
    // ========================================================================

    TCanvas* cNuOrigin = new TCanvas("cNuOrigin", "True Neutrino Origin", 1600, 1200);
    hTrueOrigin->GetXaxis()->SetTitle("True Neutrino Origin");
    hTrueOrigin->GetYaxis()->SetTitle("Interactions");
    hTrueOrigin->SetFillColorAlpha(fillColour, 0.7);
    hTrueOrigin->SetLineColor(kBlack);
    hTrueOrigin->LabelsOption("v", "X");
    hTrueOrigin->Draw("HIST TEXT0");
    cNuOrigin->Print("plots/trueNuOrigin.png");

    // ========================================================================
    // 5. OVERALL NEUTRINO ENERGY
    // ========================================================================

    TCanvas* cNuEnergy = new TCanvas("cNuEnergy", "True Neutrino Energy", 1600, 1200);

    hTrueNuEnergy->GetXaxis()->SetTitle("True E_{#nu} [GeV]");
    hTrueNuEnergy->GetYaxis()->SetTitle("Interactions");
    hTrueNuEnergy->SetFillColorAlpha(fillColour,0.7);
    hTrueNuEnergy->SetLineColor(kBlack);
    hTrueNuEnergy->Draw("HIST");
    cNuEnergy->Print("plots/trueNuEnergy_new.png");

    // ========================================================================
    // 6. FINAL-STATE TOPOLOGY DISTRIBUTION
    // ========================================================================

    std::vector<int> populatedTopologies;

    for (int topology = 0; topology < kNTopologies; ++topology) {

        if (topologyCounts.at(topology) > 0) {
            populatedTopologies.push_back(topology);
        }
    }

    TH1I* hTopology = new TH1I("hTopology","", static_cast<int>(populatedTopologies.size()), 0.0, static_cast<double>(populatedTopologies.size()));

    for (size_t i = 0; i < populatedTopologies.size(); ++i)
    {
        const int topology = populatedTopologies.at(i);
        const int bin = static_cast<int>(i) + 1;
        hTopology->SetBinContent(bin, topologyCounts.at(topology));
        hTopology->GetXaxis()->SetBinLabel(bin,topologyLabels.at(topology).c_str());
    }

    TCanvas* cTopology =new TCanvas("cTopology","Final-state topologies", 1800, 1100);

    cTopology->SetLeftMargin( 0.12);
    cTopology->SetRightMargin(0.05);
    cTopology->SetBottomMargin(0.30);

    hTopology->SetTitle("Background Final-State Topology Distribution After Preselection");
    hTopology->GetXaxis() ->SetTitle("True Final-State Topology");
    hTopology->GetYaxis()->SetTitle("Interactions");
    hTopology->GetXaxis()->SetTitleOffset(3.5);
    hTopology->SetMinimum(0.0);
    hTopology->SetMaximum( 1.20 *hTopology->GetMaximum());
    hTopology->LabelsOption("v","X" );
    hTopology->SetFillColorAlpha(fillColour,0.7);
    hTopology->SetLineColor(kBlack);
    hTopology->SetLineWidth(2);
    hTopology->Draw("HIST TEXT0");
    cTopology->Print("plots/finalStateTopologiesBkg_new.png");

    // ========================================================================
    // COLOURS FOR STACKS
    // ========================================================================

    const std::array<
        int,
        kNModeStackCategories
    > modeColours = {
        kGray + 1,
        kAzure + 1,
        kOrange + 7,
        kGreen + 2,
        kRed - 4,
        kViolet - 4,
        kCyan + 1,
        kPink + 1,
        kYellow + 1,
        kTeal + 2,
        kBlue - 7,
        kOrange - 3,
        kSpring + 5,
        kMagenta - 2,
        kViolet + 1,

        kAzure + 7, // Cosmic
        kRed + 1, // Signal
        kAzure - 9 // Dirt
    };

    const std::array<
        int,
        kNTopologies
    > topologyColours = {

        kAzure + 1,
        kAzure + 6,
        kBlue - 7,
        kOrange + 7,
        kOrange + 1,
        kRed - 4,
        kPink + 1,
        kViolet - 4,
        kGreen + 2,
        kGreen - 6,
        kSpring + 5,
        kCyan + 1,
        kTeal + 2,
        kYellow + 1,
        kMagenta - 2,
        kViolet + 1,
        kGray + 1,
        kRed + 1,
        kAzure + 7
    };

    // ========================================================================
    // STACKED INTERACTION MODE VS NEUTRINO ENERGY
    // ========================================================================

    THStack* hsModeVsNuE = new THStack("hsModeVsNuE","Surviving Background by Interaction Mode;True E_{#nu} [GeV];Interactions");
    TLegend* legMode =new TLegend(0.76, 0.45, 0.95, 0.90);

    legMode->SetBorderSize(0);
    legMode->SetFillStyle(0);
    std::string label;

    for (int modeIndex = 0;modeIndex < kNModeStackCategories;++modeIndex)
    {
        if (hNuEnergyByMode.at(modeIndex)->GetEntries() == 0) {
            continue;
        }

        if(modeIndex < kNModeCategories){
            label = modeLabels.at(modeIndex);
        }
        else if(modeIndex == kCosmicModeStack){
            label = "Cosmic";
        }
        else if(modeIndex == kSignalModeStack){
            label = "Signal";
        }
        else if(modeIndex == kDirtModeStack){
            label = "Dirt";
        }

        hNuEnergyByMode.at(modeIndex)->SetFillColorAlpha(modeColours.at(modeIndex), 0.75);
        hNuEnergyByMode.at(modeIndex)->SetLineColor( kBlack );
        hsModeVsNuE->Add(hNuEnergyByMode.at(modeIndex));
        legMode->AddEntry(hNuEnergyByMode.at(modeIndex), label.c_str(), "f");

    }

    TCanvas* cModeVsNuE = new TCanvas("cModeVsNuE", "Interaction Mode vs Neutrino Energy", 1800, 1200);
    cModeVsNuE->SetRightMargin(0.25);

    hsModeVsNuE->Draw("HIST");
    hsModeVsNuE->GetXaxis()->SetTitle("True E_{#nu} [GeV]" );
    hsModeVsNuE->GetYaxis()->SetTitle("Interactions");
    legMode->Draw();
    cModeVsNuE->Print("plots/modeVsNuEnergy_bkg.png");

    // ========================================================================
    // STACKED TOPOLOGY VS NEUTRINO ENERGY
    // ========================================================================

    THStack* hsTopologyVsNuE = new THStack("hsTopologyVsNuE", "Surviving Background by Final-State Topology;True E_{#nu} [GeV];Interactions");
    TLegend* legTopology = new TLegend(0.74, 0.32, 0.97, 0.91);

    legTopology->SetBorderSize(0);
    legTopology->SetFillStyle(0);
    legTopology->SetTextSize(0.025);

    for (int topology = 0;topology < kNTopologies;++topology)
    {
        if (hNuEnergyByTopology.at(topology)->GetEntries() == 0
        ) {
            continue;
        }

        hNuEnergyByTopology.at(topology)->SetFillColorAlpha(topologyColours.at(topology), 0.75);
        hNuEnergyByTopology.at(topology)->SetLineColor(kBlack);
        hsTopologyVsNuE->Add(hNuEnergyByTopology.at(topology));
        legTopology->AddEntry(hNuEnergyByTopology.at(topology), topologyLabels.at(topology).c_str(), "f");
    }

    TCanvas* cTopologyVsNuE =new TCanvas("cTopologyVsNuE", "Topology vs Neutrino Energy", 1800, 1200);
    cTopologyVsNuE->SetRightMargin(0.30);

    hsTopologyVsNuE->Draw("HIST");
    hsTopologyVsNuE->GetXaxis()->SetTitle("True E_{#nu} [GeV]" );
    hsTopologyVsNuE->GetYaxis()->SetTitle("Interactions");

    legTopology->Draw();
    cTopologyVsNuE->Print("plots/topologyVsNuEnergy_bkg.png");

    // ========================================================================
    // STACKED INTERACTION MODE VS TMVA INPUTS
    // ========================================================================

   /* for (int i = 0; i < nVars; ++i){
        std::string varName = inputVars[i];
        std::string stackName = "hsModeVs" + varName;

        THStack* hsModeVsTMVA = new THStack(stackName.c_str(),("Surviving Background by Interaction Mode;"+varName+";Interactions").c_str());
        TLegend* legModeTMVA = new TLegend(0.76, 0.45, 0.95, 0.90);

        legModeTMVA->SetBorderSize(0);
        legModeTMVA->SetFillStyle(0);

        for (int modeIndex = 0;modeIndex < kNModeCategories;++modeIndex){
            if (varToVarByMode[varName].at(modeIndex)->GetEntries() == 0) {continue;}

            varToVarByMode[varName].at(modeIndex)->SetFillColorAlpha(modeColours.at(modeIndex), 0.75);
            varToVarByMode[varName].at(modeIndex)->SetLineColor(kBlack);
            hsModeVsTMVA->Add(varToVarByMode[varName].at(modeIndex));
            legModeTMVA->AddEntry(varToVarByMode[varName].at(modeIndex), modeLabels.at(modeIndex).c_str(), "f");

        }

        TCanvas* cModeVsTMVA = new TCanvas(("cModeVs"+varName).c_str(), ("Interaction Mode vs"+varName).c_str(), 1800, 1200);
        cModeVsTMVA->SetRightMargin(0.25);

        hsModeVsTMVA->Draw("HIST");
        hsModeVsTMVA->GetXaxis()->SetTitle(varName.c_str());
        hsModeVsTMVA->GetYaxis()->SetTitle("Interactions");
        legModeTMVA->Draw();
        cModeVsTMVA->Print(("plots/modeVs"+varName+"_bkg.png").c_str());

        delete hsModeVsTMVA;
        delete legModeTMVA;
    } */


    // ========================================================================
    // STACKED TOPOLOGY VS TMVA INPUTS
    // ========================================================================

  /*  for (int i = 0; i < nVars; ++i){
        std::string varName = inputVars[i];

        THStack* hsTopologyVsTMVA = new THStack(("hsTopologyVs"+varName).c_str(), ("Surviving Background by Final-State Topology;"+varName+";Interactions").c_str());
        TLegend* legTopologyTMVA = new TLegend(0.74, 0.32, 0.97, 0.91);

        legTopologyTMVA->SetBorderSize(0);
        legTopologyTMVA->SetFillStyle(0);
        legTopologyTMVA->SetTextSize(0.025);

        for (int topology = 0;topology < kNTopologies;++topology){

            if (varToVarByTopology[varName].at(topology)->GetEntries() == 0) {continue;}

            varToVarByTopology[varName].at(topology)->SetFillColorAlpha(topologyColours.at(topology), 0.75);
            varToVarByTopology[varName].at(topology)->SetLineColor(kBlack);
            hsTopologyVsTMVA->Add(varToVarByTopology[varName].at(topology));
            legTopologyTMVA->AddEntry(varToVarByTopology[varName].at(topology), topologyLabels.at(topology).c_str(), "f");
    }

        TCanvas* cTopologyVsTMVA = new TCanvas(("cTopologyVs"+varName).c_str(), ("Topology vs "+varName).c_str(), 1800, 1200);
        cTopologyVsTMVA->SetRightMargin(0.30);

        hsTopologyVsTMVA->Draw("HIST");
        hsTopologyVsTMVA->GetXaxis()->SetTitle(varName.c_str());
        hsTopologyVsTMVA->GetYaxis()->SetTitle("Interactions");

        legTopologyTMVA->Draw();
        cTopologyVsTMVA->Print(("plots/topologyVs"+varName+"_bkg.png").c_str());

        delete hsTopologyVsTMVA;
        delete legTopologyTMVA;
    } */

    // ========================================================================
    // MODE VS TOPOLOGY MATRIX
    // ========================================================================

    TCanvas* cModeVsTopology = new TCanvas("cModeVsTopology","Mode vs Topology", 2000, 1400);

    cModeVsTopology->SetRightMargin(0.15);
    cModeVsTopology->SetBottomMargin(0.30);
    cModeVsTopology->SetLeftMargin(0.15);

    hModeVsTopology->GetXaxis()->LabelsOption("v");
    hModeVsTopology->GetXaxis()->SetTitle("Final-State Topology");
    hModeVsTopology->GetYaxis()->SetTitle("Interaction Mode");
    hModeVsTopology->Draw("COLZ TEXT");

    cModeVsTopology->Print("plots/modeVsTopology_bkg.png");


    // ========================================================================
    // FINAL-STATE MULTIPLICITY PLOTS
    // ========================================================================

    std::array<TH1*, 5> multiplicityHists = {
        hNProtons,
        hNNeutrons,
        hNPions,
        hNPhotons,
        hNStrange
    };

    const std::array<std::string, 5> multiplicityNames = {
        "Proton",
        "Neutron",
        "Pion",
        "Photon",
        "Strange Hadron"
    };

    const std::array<std::string, 5> multiplicityFiles = {
        "plots/nPrimaryProtons_new.png",
        "plots/nPrimaryNeutrons_new.png",
        "plots/nPrimaryPions_new.png",
        "plots/nPrimaryPhotons_new.png",
        "plots/nPrimaryStrange_new.png"
    };

    for (size_t i = 0;i < multiplicityHists.size();++i)
    {
        TCanvas* c = new TCanvas(Form("cMultiplicity_%zu", i),"", 1400, 1000);

        multiplicityHists.at(i)->GetXaxis()->SetTitle(Form("Number of Primary %ss",multiplicityNames.at(i).c_str()));
        multiplicityHists.at(i)->GetYaxis()->SetTitle("Interactions");
        multiplicityHists.at(i)->SetFillColorAlpha(fillColour, 0.7);
        multiplicityHists.at(i)->SetLineColor(kBlack);
        multiplicityHists.at(i)->Draw("HIST TEXT0");
        c->Print(multiplicityFiles.at(i).c_str());
    }

    // ========================================================================
    // LEADING PARTICLE MOMENTA
    // ========================================================================

    std::array<TH1F*, 3> momentumHists = {
        hLeadingProtonP,
        hLeadingPionP,
        hLeadingPhotonP
    };

    const std::array<std::string, 3> momentumTitles = {
        "Leading Primary Proton Momentum",
        "Leading Primary Pion Momentum",
        "Leading Primary Photon Momentum"
    };

    const std::array<std::string, 3> momentumFiles = {
        "plots/leadingProtonP_new.png",
        "plots/leadingPionP_new.png",
        "plots/leadingPhotonP_new.png"
    };

    for (size_t i = 0;i < momentumHists.size();++i)
    {
        TCanvas* c = new TCanvas(Form("cMomentum_%zu", i), "", 1400, 1000);

        momentumHists.at(i)->SetTitle(momentumTitles.at(i).c_str());
        momentumHists.at(i)->GetXaxis()->SetTitle("True Momentum [GeV/c]");
        momentumHists.at(i)->GetYaxis()->SetTitle("Particles");
        momentumHists.at(i)->SetFillColorAlpha(fillColour, 0.7);
        momentumHists.at(i)->SetLineColor(kBlack);
        momentumHists.at(i)->Draw("HIST");

        c->Print(momentumFiles.at(i).c_str());
    }
}