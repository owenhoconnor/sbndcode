#define eventClassification_cxx
#include "eventClassification.h"
#include <TH2.h>
#include <TStyle.h>
#include <TCanvas.h>
#include "GenieHypXsecWeight.h"
#include <string>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <map>
#include <iomanip>
#include <stdexcept>

enum eventType {
   Signal,
   Hyperon,
   Beam,
   Dirt,
   Cosmic
};

void eventClassification::Loop()
{
//   In a ROOT session, you can do:
//      root> .L eventClassification.C
//      root> eventClassification t
//      root> t.GetEntry(12); // Fill t data members with entry number 12
//      root> t.Show();       // Show values of entry 12
//      root> t.Show(16);     // Read and show values of entry 16
//      root> t.Loop();       // Loop on all entries
//

//     This is the loop skeleton where:
//    jentry is the global entry number in the chain
//    ientry is the entry number in the current Tree
//  Note that the argument to GetEntry must be:
//    jentry for TChain::GetEntry
//    ientry for TTree::GetEntry and TBranch::GetEntry
//
//       To read only selected branches, Insert statements like:
// METHOD1:
//    fChain->SetBranchStatus("*",0);  // disable all branches
//    fChain->SetBranchStatus("branchname",1);  // activate branchname
// METHOD2: replace line
//    fChain->GetEntry(jentry);       //read all branches
//by  b_branchname->GetEntry(ientry); //read only this branch
   if (fChain == 0) return;


   int nEvents[3] = {0};
   nEvents[0] = 155746; // number of events in all hyperon files
   nEvents[1] = nEvents[0]; // any hyperon event
   nEvents[2] = 242298 + nEvents[0]; // num of events in beam files + num of events in hyp files

   // POT Calculation

   TChain *srChainHyperons = new TChain("ana/subRunTree");
   TChain *srChainProd = new TChain("ana/subRunTree");
   srChainHyperons->Add("$SBND_DATA/hyperons/dev/analyzer/anaOut_hyp.root");
   srChainProd->Add("$SBND_DATA/hyperons/dev/analyzer/anaOut_prod.root");

   double potHyperons = 0;
   double potProd = 0;
   double totPotHyperons = 0;
   double totPotProd = 0;

   srChainHyperons->SetBranchAddress("pot", &potHyperons);
   srChainProd->SetBranchAddress("pot", &potProd);

   const Long64_t nHypSubRuns = srChainHyperons->GetEntries();
   const Long64_t nProdSubRuns = srChainProd->GetEntries();

   for (Long64_t iEntry = 0; iEntry < nHypSubRuns; ++iEntry){
      srChainHyperons->GetEntry(iEntry);
      totPotHyperons += potHyperons;
   }
   for (Long64_t iEntry = 0; iEntry < nProdSubRuns; ++iEntry){
      srChainProd->GetEntry(iEntry);
      totPotProd += potProd;
   }

   if (!std::isfinite(totPotHyperons) || totPotHyperons <= 0 ||
       !std::isfinite(totPotProd) || totPotProd <= 0) {
      throw std::runtime_error("Invalid sample POT");
   }

   double potSBND = 1.0e21;
   double hyperonPotFactor = potSBND/totPotHyperons;
   double prodPotFactor = potSBND/totPotProd;


   std::cout<<"Total POT in Hyperon files = "<<totPotHyperons<<std::endl;
   std::cout<<"Total POT in Production files = "<<totPotProd<<std::endl;
   std::cout<<"Scale factor for Hyperon files = "<<hyperonPotFactor<<std::endl;
   std::cout<<"Scale factor for Production files = "<<prodPotFactor<<std::endl;

   // GENIE Hyperon Correction Weights

   const char* sbndData = std::getenv("SBND_DATA");
   if (!sbndData || !*sbndData) {throw std::runtime_error("SBND_DATA is not set");}

   const std::string weightDir = std::string(sbndData) + "/hyperons/genie_hyp_weights/";
   const std::string muWeightFile = weightDir + "hyp_xsec_weights_mu.root";
   const std::string eWeightFile = weightDir + "hyp_xsec_weights_e.root";

   GenieHypXsecWeight::Weights W;

   if (!W.load(muWeightFile.c_str(), eWeightFile.c_str()) || !W.haveE) {
      throw std::runtime_error("Failed to load GENIE hyperon weight tables");
   }

   // Output file creation

   TFile *sigFile = TFile::Open("$SBND_DATA/hyperons/dev/preselection/eventClassification_output_sig.root", "RECREATE");

   if (!sigFile || sigFile->IsZombie()){
	   std::cerr<<"Could not open file!"<<std::endl;
	   return;
   }

   sigFile->cd();
   TTree *signalTree = fChain->CloneTree(0);
   signalTree->SetName("tree");
   signalTree->SetDirectory(sigFile);

   TFile *bkgFile = TFile::Open("$SBND_DATA/hyperons/dev/preselection/eventClassification_output_bkg.root", "RECREATE");

   if (!bkgFile || bkgFile->IsZombie()){
	   std::cerr<<"Could not open file!"<<std::endl;
	   return;
   }

   bkgFile->cd();
   TTree *bkgTree = fChain->CloneTree(0);
   bkgTree->SetName("tree");
   bkgTree->SetDirectory(bkgFile);

   TFile *cosmicFile = TFile::Open("$SBND_DATA/hyperons/dev/preselection/eventClassification_output_cosmic.root", "RECREATE");

   if (!cosmicFile || cosmicFile->IsZombie()){
	   std::cerr<<"Could not open file!"<<std::endl;
	   return;
   }

   cosmicFile->cd();
   TTree *cosmicTree = fChain->CloneTree(0);
   cosmicTree->SetName("tree");
   cosmicTree->SetDirectory(cosmicFile);

   TFile* outFile = TFile::Open("$SBND_DATA/hyperons/dev/preselection/eventClassification_output.root", "RECREATE");
   if (!outFile || outFile->IsZombie()){
      std::cerr<<"Could not open file!"<<std::endl;
      return;
   }

   outFile->cd();
   TTree *outTree = fChain->CloneTree(0);
   outTree->SetName("tree");
   outTree->SetDirectory(outFile);

   int sampleType = -1;
   int chosenTruthIdx;
   int nuSliceIdx;
   int nuSliceKey;
   int nTracks = 0;
   int nShowers = 0;
   float potWeight = 1.0;
   float genieHypWeight = 1.0;
   float eventWeight = potWeight * genieHypWeight;

   signalTree->Branch("potWeight", &potWeight);
   bkgTree->Branch("potWeight", &potWeight);
   cosmicTree->Branch("potWeight", &potWeight);
   outTree->Branch("potWeight", &potWeight);

   signalTree->Branch("genieHypWeight", &genieHypWeight);
   bkgTree->Branch("genieHypWeight", &genieHypWeight);
   cosmicTree->Branch("genieHypWeight", &genieHypWeight);
   outTree->Branch("genieHypWeight", &genieHypWeight);

   signalTree->Branch("eventWeight", &eventWeight);
   bkgTree->Branch("eventWeight", &eventWeight);
   cosmicTree->Branch("eventWeight", &eventWeight);
   outTree->Branch("eventWeight", &eventWeight);

   signalTree->Branch("sampleType", &sampleType);
   bkgTree->Branch("sampleType", &sampleType);
   cosmicTree->Branch("sampleType", &sampleType);
   outTree->Branch("sampleType", &sampleType);

   signalTree->Branch("chosenTruthIdx", &chosenTruthIdx);
   bkgTree->Branch("chosenTruthIdx", &chosenTruthIdx);
   cosmicTree->Branch("chosenTruthIdx", &chosenTruthIdx);
   outTree->Branch("chosenTruthIdx", &chosenTruthIdx);

   signalTree->Branch("nuSliceIdx", &nuSliceIdx);
   bkgTree->Branch("nuSliceIdx", &nuSliceIdx);
   cosmicTree->Branch("nuSliceIdx", &nuSliceIdx);
   outTree->Branch("nuSliceIdx", &nuSliceIdx);

   signalTree->Branch("nTracks", &nTracks);
   bkgTree->Branch("nTracks", &nTracks);
   cosmicTree->Branch("nTracks", &nTracks);
   outTree->Branch("nTracks", &nTracks);

   signalTree->Branch("nShowers", &nShowers);
   bkgTree->Branch("nShowers", &nShowers);
   cosmicTree->Branch("nShowers", &nShowers);
   outTree->Branch("nShowers", &nShowers);

   // Closest-vertex distance is local to each event (see below).
   int nSignalHyp = 0;
   int nSignalProd = 0;
   double nSignal = 0.0;
   int nHyperonRaw = 0;
   double nHyperon = 0.0;
   int nBkgRaw = 0;
   double nBkg = 0.0;
   int nDirtHyp = 0; // separate dirt samples as they are from different POT and will need to be scaled differently
   int nDirtProd = 0;
   double nDirt = 0.0;
   double nCosmic = 0.0;
   int nCosmicInTrueFV = 0;
   float nSignalInDentTrueFV = 0;
   int nSignalHypInDentTrueFV = 0;
   int nSignalProdInDentTrueFV = 0;
   float nHyperonInDentTrueFV = 0;
   int nBkgInDentTrueFVRaw = 0;
   float nBkgInDentTrueFV = 0;
   float nCosmicInDentTrueFV = 0;
   double nInRecoFVSig = 0.0;
   double nInRecoFVHyperon = 0.0;
   double nInRecoFVBkg = 0.0;
   double nInRecoFVDirt = 0.0;
   double nInRecoFVCosmic = 0.0;
   double nGoodTopoSig = 0.0;
   double nGoodTopoHyperon = 0.0;
   double nGoodTopoBkg = 0.0;
   double nGoodTopoDirt = 0.0;
   double nGoodTopoCosmic = 0.0;

   // GENIE hyperon-QE reweighting diagnostics (unweighted event counts).
   std::map<int, long long> hypEligibleByPDG;
   std::map<int, double> hypSumWeightsByPDG;
   std::map<int, long long> hypPrimaryStatusCodes;
   long long nHypWeightInvalidInputs = 0;
   long long nHypWeightMultiplePrimaries = 0;
   long long nHypWeightApplied = 0;
   long long nHypWeightUnit = 0;

   double sumPotWeights[5] = {};
   double sumCorrectedWeights[5] = {};
   long long rawCategoryCounts[5] = {};
   long long zeroTruth[2][2] = {}; // sample (hyperon, production), cosmic flag
   long long nSignalWithoutEvaluatedWeight = 0;
   long long nSignalRejectedByDefinition = 0;
   long long nSignalProdExcluded = 0;
   long long nHypWeightNotEvaluated = 0;

   int nBeamOrigin = 0;
   int nBeamOriginBkg = 0;
   int nCosmicOrigin = 0;
   int nCosmicOriginBkg = 0;
   int nUnknownOrigin = 0;
   int nUnknownOriginBkg = 0;
   bool isCosmic;

   int nSlicesSkipped = 0;
   int sliceSizeMissmatch = 0;
   int nSingleIntEventsHyp = 0;
   int nMultiIntEventsHyp = 0;
   int nZeroIntEventsHyp = 0;
   int nSingleIntEventsProd = 0;
   int nMultiIntEventsProd = 0;
   int nZeroIntEventsProd = 0;

   Long64_t nentries = fChain->GetEntries();
   std::cout<<"nentries ="<<nentries<<std::endl;

   TChain* inputChain = dynamic_cast<TChain*>(fChain);
   if (inputChain) {
      std::cout << "Input chain files:" << std::endl;
      inputChain->GetListOfFiles()->Print();

      std::cout << "Number of trees: "<< inputChain->GetNtrees() << std::endl;
   }

   std::cout << "Total input entries: "<< fChain->GetEntries() << std::endl;
   Long64_t nInputHyperonEvents = 0;
   Long64_t nInputProdEvents = 0;



   Long64_t nbytes = 0, nb = 0;
   for (Long64_t jentry=0; jentry<nentries;jentry++) {
      Long64_t ientry = LoadTree(jentry);
      if (ientry < 0) break;
      nb = fChain->GetEntry(jentry);   nbytes += nb;
      // if (Cut(ientry) < 0) continue;

      const int treeNumber = fChain->GetTreeNumber();
      const bool isHyperonSample = (treeNumber == 0);
      const bool isProdSample = (treeNumber == 1);

      if (isHyperonSample) {++nInputHyperonEvents;}
      if (isProdSample) {++nInputProdEvents;}

      // --------------------------------
      // Define and reset per event variables
      // --------------------------------

      std::cout<<"----------------------------------------------------------------"<<std::endl;
      std::cout<<"Processing event "<<jentry<<" of "<<nentries<<std::endl;

      nuSliceIdx = -1;
      nuSliceKey = -1;
      chosenTruthIdx = -1;
      sampleType = -1;
      potWeight = 1.0f;
      genieHypWeight = 1.0f;
      eventWeight = 1.0f;

      // ---------------------------------------------------
      // Choose slice with highest nuScore (nuSlice) and use to assign event as cosmic or not
      // ---------------------------------------------------

     if (sliceID->size()==0){
      nSlicesSkipped++;
      continue;
     }

     if(sliceID->size() == sliceNuScore->size()){
      float highestNuScore = -1; 
      for (int i = 0; i < sliceID->size(); ++i){
         float nuScore = sliceNuScore->at(i);

         if (nuScore > highestNuScore || i == 0){
            highestNuScore = nuScore;
            nuSliceIdx = i;
            nuSliceKey = sliceKey->at(i);
         }
      }
   }

   if(sliceID->size() != sliceNuScore->size()){
      sliceSizeMissmatch++;
      continue;
   }

     // Assignment of nuSlice PFPs to track or shower based on trackScore -> question: how often does a pfp with <0.5 track score have a shower?

     nTracks = 0;
     nShowers = 0;
     for(int i = 0; i < pfpSelfID->size(); ++i){
      if(pfpSliceKey->at(i) != nuSliceKey){continue;}
       
         if(pfpTrackScore->at(i) > 0.5){
            nTracks++;
         }
         else if (pfpTrackScore->at(i) <= 0.5 && pfpTrackScore->at(i) >= 0.0){
            nShowers++;
         }
      }

   isCosmic = false;
   if (sliceTrueOrigin->at(nuSliceIdx) == 2){
      isCosmic = true;
   }

   // Count zero-neutrino-truth events before any truth-dependent early exit.
   if (trueNuVtxX->empty()) {
      ++zeroTruth[isHyperonSample ? 0 : 1][isCosmic ? 1 : 0];
   }

   // --------------------
   // Pileup % Calculation
   // --------------------

   if(isHyperonSample){
      if(!isCosmic){
            if(trueNuVtxX->size() == 0){
               nZeroIntEventsHyp++;
               continue;
            }
            if (trueNuVtxX->size() == 1){nSingleIntEventsHyp++;}
            if (trueNuVtxX->size() > 1){nMultiIntEventsHyp++;}
         }
   }

   if (isProdSample)
   {
      int nNuIntInTrueFV = 0;

      for (size_t iVtx = 0; iVtx < trueNuVtxX->size(); ++iVtx)
      {
         const float x = trueNuVtxX->at(iVtx);
         const float y = trueNuVtxY->at(iVtx);
         const float z = trueNuVtxZ->at(iVtx);
         const bool inTrueFV = std::abs(x) < 180 && std::abs(y) < 180 && z > 10 && z < 450;

        if (inTrueFV){++nNuIntInTrueFV;}
    }

    if(nNuIntInTrueFV == 0){++nZeroIntEventsProd;}
    else if(nNuIntInTrueFV == 1){++nSingleIntEventsProd;}
    else{++nMultiIntEventsProd;}
   }

      // ------------------------------------------------------------
      // Choose the MCTruth index corresponding to the true neutrino interaction vertex 
      // closest to the reconstructed vertex
      // ------------------------------------------------------------

      float recoVtxX = sliceVtxX->at(nuSliceIdx);
      float recoVtxY = sliceVtxY->at(nuSliceIdx);
      float recoVtxZ = sliceVtxZ->at(nuSliceIdx);
      TVector3 recoVtx(recoVtxX, recoVtxY, recoVtxZ);
      if(trueNuVtxX->empty()){continue;} // skip if there are no vertices (no MCTruth)

      float shortestDistTrueToRecoVtx = std::numeric_limits<float>::infinity();
      for (int i = 0; i < trueNuVtxX->size(); i++){
         TVector3 trueVtx(trueNuVtxX->at(i), trueNuVtxY->at(i), trueNuVtxZ->at(i));
         float distTrueToRecoVtx = (trueVtx - recoVtx).Mag();
         if (i == 0 || distTrueToRecoVtx < shortestDistTrueToRecoVtx){
            shortestDistTrueToRecoVtx = distTrueToRecoVtx;
            chosenTruthIdx = i;
         }

         // Check if origin of MCTruth (cosmic or beam) NOTE: TRUE ORIGIN IS ALWAYS BEAM FOR BOTH HYPERON AND BEAM (use trueSliceOrigin instead), prob should depricate trueOrigin

         //std::cout<<"MCTruth at index "<<i<<" has origin "<<trueOrigin->at(i)<<std::endl;
         //if (trueOrigin->at(i) == 1){nBeamOrigin++;}
         //if (trueOrigin->at(i) == 2){nCosmicOrigin++;}
         //if (trueOrigin->at(i) != 1 && trueOrigin->at(i) != 2){nUnknownOrigin++;}
      }

      //std::cout<<"Chosen MCTruth has index"<<chosenTruthIdx<<" and origin"<<trueOrigin->at(chosenTruthIdx)<<std::endl;

      // ------------------------------------------------------------
      // First loop over primary particles in the event to determine if the event contains a primary Sigma0, primary anti-muon, good Lambda, and good photon
      // ------------------------------------------------------------

      bool isInDentTrueFV = false;
      bool isInTrueFV = false;
      bool isInRecoFV = false;
      bool isInDentRecoFV = false;

      if (std::abs(trueNuVtxX->at(chosenTruthIdx)) < 180 && 
         std::abs(trueNuVtxY->at(chosenTruthIdx)) < 180 && 
         trueNuVtxZ->at(chosenTruthIdx) < 450 &&
         trueNuVtxZ->at(chosenTruthIdx) > 10){
         isInTrueFV = true;
      }

      if (std::abs(trueNuVtxX->at(chosenTruthIdx)) < 180 && 
         trueNuVtxY->at(chosenTruthIdx) < 100 && trueNuVtxY->at(chosenTruthIdx) > -180 && 
         trueNuVtxZ->at(chosenTruthIdx) < 250 &&
         trueNuVtxZ->at(chosenTruthIdx) > 10){
         isInDentTrueFV = true;
      }

      int sigmaTrackID = -1;
      bool hasPrimarySigma0 = false;
      bool hasPrimaryMuPlus = false;
      bool hasPrimaryKaonOrPi0 = false;
      for (int i = 0; i < truePDG->size(); i++){

         // skip if the particle is not a primary particle

         if(trueGeneration->at(i) != 0){continue;}

         if (trueMCTruthIndex->at(i) != chosenTruthIdx){continue;}

         const int absPDG = std::abs(truePDG->at(i));
         if (absPDG == 111 || absPDG == 321 || absPDG == 311 ||
             absPDG == 310 || absPDG == 130) {
            hasPrimaryKaonOrPi0 = true;
         }

         if(truePDG->at(i) == 3212){
            hasPrimarySigma0 = true;
            sigmaTrackID = trueTrackID->at(i);
         }

         if(truePDG->at(i) == -13){
            hasPrimaryMuPlus = true;
         }
      }

      // Now loop over second generation particles

      int lambdaTrackID = -1;
      bool hasSigmaLambda = false;  
      bool hasSigmaGamma = false;

      for (int i = 0; i < truePDG->size(); i++){
         if(trueMCTruthIndex->at(i) != chosenTruthIdx){continue;}

         if(trueGeneration->at(i) != 1){continue;}

         if(trueMotherTrackID->at(i) == sigmaTrackID){
            if(truePDG->at(i) == 3122){
               hasSigmaLambda = true;
               lambdaTrackID = trueTrackID->at(i);
            }

            if(truePDG->at(i) == 22){
               hasSigmaGamma = true;
            }
         }
      }

      // Finally follow the Lambda

      bool hasLambdaProton = false;
      bool hasLambdaPionMinus = false;

      for (int i = 0; i < truePDG->size(); i++){
         if(trueMCTruthIndex->at(i) != chosenTruthIdx){continue;}

         if(trueGeneration->at(i) != 2){continue;}

         if(trueMotherTrackID->at(i) == lambdaTrackID){
            if(truePDG->at(i) == 2212){
               hasLambdaProton = true;
            }

            if(truePDG->at(i) == -211){
               hasLambdaPionMinus = true;
            }
         }
      }

      // Signal definition
      bool hasCorrectSigmaDecay = hasSigmaLambda && hasSigmaGamma;
      bool hasCorrectLambdaDecay = hasLambdaProton && hasLambdaPionMinus;
      const bool validInteraction =
          chosenTruthIdx >= 0 && trueNuPDG && trueCCNC && trueIntMode &&
          static_cast<size_t>(chosenTruthIdx) < trueNuPDG->size() &&
          static_cast<size_t>(chosenTruthIdx) < trueCCNC->size() &&
          static_cast<size_t>(chosenTruthIdx) < trueIntMode->size();
      const bool isCCQE = validInteraction &&
          trueCCNC->at(chosenTruthIdx) == 0 &&
          trueIntMode->at(chosenTruthIdx) == 0;
      const bool oldSignal = isInTrueFV && hasPrimarySigma0 &&
          hasPrimaryMuPlus && hasCorrectSigmaDecay && hasCorrectLambdaDecay && !isCosmic;
      const bool isSignal = oldSignal && isCCQE &&
          trueNuPDG->at(chosenTruthIdx) == -14 && !hasPrimaryKaonOrPi0;
      if (oldSignal && !isSignal) ++nSignalRejectedByDefinition;

      // ------------------------------------------------------------
      // GENIE QEL-CC-LAMBDA cross-section correction.
      // Uses the selected MCTruth and its generation-zero hyperon.
      // With no GTruth::fHitNucP4 branch, E_rest ~= E_nu (nucleon at rest).
      // This is a differential xsec weight, NOT a POT scale factor.
      // ------------------------------------------------------------
      bool weightEvaluated = false;
      int weightHyperonPDG = 0;
      int nPrimaryWeightHyperons = 0;
      const bool validTruthKinematics =
          chosenTruthIdx >= 0 &&
          trueNuPDG && chosenTruthIdx < static_cast<int>(trueNuPDG->size()) &&
          trueCCNC && chosenTruthIdx < static_cast<int>(trueCCNC->size()) &&
          trueIntMode && chosenTruthIdx < static_cast<int>(trueIntMode->size()) &&
          trueNuEnergy && chosenTruthIdx < static_cast<int>(trueNuEnergy->size()) &&
          trueQSqr && chosenTruthIdx < static_cast<int>(trueQSqr->size());

      if (validTruthKinematics && !isCosmic &&
          (trueNuPDG->at(chosenTruthIdx) == -14 ||
           trueNuPDG->at(chosenTruthIdx) == -12) &&
          trueCCNC->at(chosenTruthIdx) == 0 &&
          trueIntMode->at(chosenTruthIdx) == 0 &&
          truePDG && trueGeneration && trueMCTruthIndex &&
          truePDG->size() == trueGeneration->size() &&
          truePDG->size() == trueMCTruthIndex->size()) {

         for (size_t p = 0; p < truePDG->size(); ++p) {
            if (trueMCTruthIndex->at(p) != chosenTruthIdx ||
                trueGeneration->at(p) != 0 ||
                !GenieHypXsecWeight::isHyperonQE(truePDG->at(p))) continue;

            ++nPrimaryWeightHyperons;
            weightHyperonPDG = truePDG->at(p);
            if (trueStatusCode && p < trueStatusCode->size())
               ++hypPrimaryStatusCodes[trueStatusCode->at(p)];
         }

         if (nPrimaryWeightHyperons > 1) ++nHypWeightMultiplePrimaries;

         // An ambiguous primary hyperon is left unweighted, not guessed.
         if (nPrimaryWeightHyperons == 1) {
            const double Enu = trueNuEnergy->at(chosenTruthIdx);
            const double Q2 = trueQSqr->at(chosenTruthIdx);
            if (std::isfinite(Enu) && Enu > 0.0 &&
                std::isfinite(Q2) && Q2 >= 0.0) {
               const double correction = W.weight(
                   trueNuPDG->at(chosenTruthIdx), weightHyperonPDG, Enu, Q2);
               if (std::isfinite(correction) && correction >= 0.0) {
                  genieHypWeight = static_cast<float>(correction);
                  weightEvaluated = true;

                  ++nHypWeightApplied;
                  ++hypEligibleByPDG[weightHyperonPDG];
                  hypSumWeightsByPDG[weightHyperonPDG] += correction;
               } else {
                  ++nHypWeightInvalidInputs;
               }
            } else {
               ++nHypWeightInvalidInputs;
            }
         }
      }
      if (genieHypWeight == 1.0f) ++nHypWeightUnit;
      if (!weightEvaluated) ++nHypWeightNotEvaluated;

      // Assign the POT factor according to the *input sample*, not
      // the reconstructed category (important for dirt and cosmics).
      potWeight = static_cast<float>(isHyperonSample ? hyperonPotFactor : prodPotFactor);
      eventWeight = potWeight * genieHypWeight;


      if (isCosmic){ // Cosmics - no cosmics in filtered hyps, so should be fine like this
         sampleType = Cosmic;
         // eventWeight already includes sample POT scaling and GENIE correction
         nCosmic += eventWeight;
         cosmicTree->Fill();
         /*if(isInTrueFV){
            nCosmicInTrueFV++;
         }
         if(isInDentTrueFV){
            nCosmicInDentTrueFV++;
         }*/
      }
      else if (isHyperonSample && isSignal){ // Sigma0 Signal
         nSignalHyp++;
         sampleType = Signal;
         // eventWeight already includes sample POT scaling and GENIE correction
         nSignal += eventWeight;
         signalTree->Fill();
         if(isInDentTrueFV){
            nSignalHypInDentTrueFV++;
            nSignalInDentTrueFV += eventWeight;
         }
      }
      else if (isHyperonSample && isInTrueFV){ // Other hyperons
         nHyperonRaw++;
         sampleType = Hyperon;
         // eventWeight already includes sample POT scaling and GENIE correction
         nHyperon += eventWeight;
         if(isInDentTrueFV){
            nHyperonInDentTrueFV += eventWeight;
         }
      }
      else if (isHyperonSample && !isInTrueFV){ // dirt in hyperon sample
         nDirtHyp++;
         sampleType = Dirt;
         // eventWeight already includes sample POT scaling and GENIE correction
         nDirt += eventWeight; // add to total dirt count, scaled to 1e21 POT
      }
      else if (isProdSample && isSignal){ // Signal in beam background sample (very rare)
         ++nSignalProdExcluded;
         continue; // exclude from analysis
       /* sampleType = Signal;
        nSignalProd++;
        // eventWeight already includes sample POT scaling and GENIE correction
        nSignal += eventWeight; // add to total signal count, scaled to 1e21 POT
        if(isInDentTrueFV){
            nSignalProdInDentTrueFV++;
            nSignalInDentTrueFV += eventWeight;
        }*/
      }
      else if (isProdSample && isInTrueFV){ // Beam background
         nBkgRaw++;
         sampleType = Beam;
         // eventWeight already includes sample POT scaling and GENIE correction
         nBkg += eventWeight; // add to total bkg count, scaled to 1e21 POT
         bkgTree->Fill();
         if(isInDentTrueFV){
            nBkgInDentTrueFVRaw++;
            nBkgInDentTrueFV += eventWeight;
         }
      }
      else if (isProdSample && !isInTrueFV){ // Dirt - for now only flag dirt from bnb2026 sample (in future, include from filt hyp too, but needs diff weight)
         sampleType = Dirt; //unsure if this is necessary correct (or best way) to flag dirt, as I believe I may be able to grab dirt property from somewhere, similar to cosmic origin
         nDirtProd++;
         // eventWeight already includes sample POT scaling and GENIE correction
         nDirt += eventWeight; // add to total dirt count, scaled to 1e21 POT
      }
      else {continue;} 

      if (sampleType >= 0 && sampleType < 5) {
         ++rawCategoryCounts[sampleType];
         sumPotWeights[sampleType] += potWeight;
         sumCorrectedWeights[sampleType] += eventWeight;
         if (sampleType == Signal && !weightEvaluated) {
            ++nSignalWithoutEvaluatedWeight;
         }
         outTree->Fill();
      }

      // Reco FV
      if (std::abs(recoVtxX) < 180 && std::abs(recoVtxY) < 180 && recoVtxZ < 450 && recoVtxZ > 10){
         isInRecoFV = true;
      }
      if (std::abs(recoVtxX) < 180 && recoVtxY < 100 && recoVtxY > -180 && recoVtxZ < 450 && recoVtxZ > 10){
         isInDentRecoFV = true;
      }

      // 3 Track + 1 Shower Topology 
      if(isInRecoFV){
         if(sampleType==Signal){nInRecoFVSig += eventWeight;}
         if(sampleType==Hyperon){nInRecoFVHyperon += eventWeight;}
         if(sampleType==Beam){nInRecoFVBkg += eventWeight;}
         if(sampleType==Dirt){nInRecoFVDirt += eventWeight;}
         if(sampleType==Cosmic){nInRecoFVCosmic += eventWeight;}
      
         if (nTracks == 3 && nShowers == 1){
            if(sampleType==Signal){nGoodTopoSig += eventWeight;}
            if(sampleType==Hyperon){nGoodTopoHyperon += eventWeight;}
            if(sampleType==Dirt){nGoodTopoDirt += eventWeight;}
            if(sampleType==Beam){nGoodTopoBkg += eventWeight;}
            if(sampleType==Cosmic){nGoodTopoCosmic += eventWeight;}
         }

      }
      
      // Count how many vertices are in the event (only for non cosmics for now)

   } // End of event loop

   std::cout << "\n========== Input Chain Diagnostics ==========\n";
std::cout << "Expected input entries: " << nentries << '\n';
std::cout << "Hyperon input events: " << nInputHyperonEvents << '\n';
std::cout << "Production input events: " << nInputProdEvents << '\n';
std::cout << "Total processed: "
          << nInputHyperonEvents + nInputProdEvents << '\n';


   sigFile->cd();
   signalTree->Write("tree"); // Write signal tree and close file
   sigFile->Close();
   delete sigFile;

   bkgFile->cd();
   bkgTree->Write("tree"); // write bkg tree
   bkgFile->Close();
   delete bkgFile;

   cosmicFile->cd();
   cosmicTree->Write("tree");
   cosmicFile->Close();
   delete cosmicFile;

   outFile->cd();
   outTree->Write("tree");
   outFile->Close();
   delete outFile;

   // calculate pileup%

   const int nEventsWithNuInFV = nSingleIntEventsProd + nMultiIntEventsProd;
   const double pileupFraction = nEventsWithNuInFV > 0 ? 100.0 * nMultiIntEventsProd / nEventsWithNuInFV : 0.0;

   std::cout<<"=============================== Pileup Info / Slice Diagnostics====================================="<<std::endl;
   std::cout<<"Total number of events where sliceID size != sliceNuScore size = "<<sliceSizeMissmatch<<std::endl;
   std::cout<<"# of beam events in true FV with 1 MCTruth  = "<<nSingleIntEventsProd<<std::endl;
   std::cout<<"# of beam events in true FV with >1 MCTruth = "<<nMultiIntEventsProd<<std::endl;
   std::cout<<"# of beam events wth 0 MCTruth = "<<nZeroIntEventsProd<<std::endl;
   std::cout<<"Beam pileup fraction = "<<pileupFraction<<std::endl;
   std::cout<<"------------ Summary of Event Counts ----------------"<<std::endl;
   std::cout<<"Total number of events processed = "<<nentries<<std::endl;
   std::cout<<"Total number of events skipped due to no slices = "<<nSlicesSkipped<<std::endl;
   std::cout<<"# Signal (scaled )=  "<<nSignal<<" from "<<nSignalHyp<<" signal in hyperon files + "<<nSignalProd<<"signal in prod files"<<std::endl;
   std::cout<<"# Hyperons (scaled )= "<<nHyperon<<std::endl;
   std::cout<<"# Beam (scaled) = "<<nBkg<<std::endl;
   std::cout<<"# Dirt (scaled) = "<<nDirt<<" from "<<nDirtHyp<<" dirt events in hyperon files + "<<nDirtProd<<" dirt events in prod files"<<std::endl;
   std::cout<<"# Cosmics (scaled) = "<<nCosmic<<std::endl;
   std::cout<<"----------- DENT True FV --------------"<<std::endl;
   std::cout<<"# Signal in DENT true FV = "<<nSignalInDentTrueFV<<std::endl;
   std::cout<<"# Hyperons in DENT true FV = "<<nHyperonInDentTrueFV<<std::endl;
   std::cout<<"# Beam in DENT true FV = "<<nBkgInDentTrueFV<<std::endl;
   //std::cout<<"# Cosmic in DENT true FV = "<<nCosmicInTrueFV<<std::endl;
   std::cout<<"----------- Reco FV --------------"<<std::endl;
   std::cout<<"# Signal after reco FV cut = "<<nInRecoFVSig<<std::endl;
   std::cout<<"# Hyperons after reco FV cut = "<<nInRecoFVHyperon<<std::endl;
   std::cout<<"# Beam after reco FV cut = "<<nInRecoFVBkg<<std::endl;
   std::cout<<"# Dirt after reco FV cut = "<<nInRecoFVDirt<<std::endl;
   std::cout<<"# Cosmic after reco FV cut = "<<nInRecoFVCosmic<<std::endl;
   std::cout<<"----------- 3+1 Topology --------------"<<std::endl;
   std::cout<<"# Signal after 3+1 topo cut = "<<nGoodTopoSig<<std::endl;
   std::cout<<"# Hyperons after 3+1 topo cut = "<<nGoodTopoHyperon<<std::endl;
   std::cout<<"# Beam after 3+1 topo cut = "<<nGoodTopoBkg<<std::endl;
   std::cout<<"# Dirt after 3+1 topo cut = "<<nGoodTopoDirt<<std::endl;
   std::cout<<"# Cosmic after 3+1 topo cut = "<<nGoodTopoCosmic<<std::endl;
   std::cout<<"================================================================"<<std::endl;
   std::cout << "================ GENIE Hyperon QE Weights ================" << std::endl;
   std::cout << "Weight prescription: E_rest = E_nu (nucleon-at-rest approximation)" << std::endl;
   std::cout << "Events with an evaluated eligible weight: " << nHypWeightApplied << std::endl;
   std::cout << "Events without evaluated weight: " << nHypWeightNotEvaluated << std::endl;
   std::cout << "Events with numerical unit weight (includes evaluated weights): " << nHypWeightUnit << std::endl;
   std::cout << "Events with ambiguous primary hyperons: " << nHypWeightMultiplePrimaries << std::endl;
   std::cout << "Eligible events with invalid weight inputs: " << nHypWeightInvalidInputs << std::endl;
   for (const auto& item : hypEligibleByPDG) {
      const int pdg = item.first;
      const double count = static_cast<double>(item.second);
      std::cout << "  Primary hyperon " << pdg << ": " << item.second
                << " events, mean GENIE weight = " << hypSumWeightsByPDG[pdg] / count
                << std::endl;
   }
   std::cout << "Status codes of candidate generation-zero hyperons:" << std::endl;
   for (const auto& item : hypPrimaryStatusCodes)
      std::cout << "  status " << item.first << ": " << item.second << std::endl;
   std::cout << "===========================================================" << std::endl;
   std::cout << "\n========== GENIE correction impact (written events) ==========\n";
   const char* categoryNames[5] = {"Signal", "Hyperon", "Beam", "Dirt", "Cosmic"};
   std::cout << std::left << std::setw(12) << "Category"
             << std::setw(12) << "Raw" << std::setw(18) << "Uncorrected"
             << std::setw(18) << "Corrected" << "Ratio\n";
   for (int i = 0; i < 5; ++i) {
      std::cout << std::left << std::setw(12) << categoryNames[i]
                << std::setw(12) << rawCategoryCounts[i]
                << std::setw(18) << sumPotWeights[i]
                << std::setw(18) << sumCorrectedWeights[i];
      if (sumPotWeights[i] > 0.0) {
         std::cout << sumCorrectedWeights[i] / sumPotWeights[i];
      } else {
         std::cout << "N/A";
      }
      std::cout << '\n';
   }
   std::cout << "Written signal without evaluated weight: " << nSignalWithoutEvaluatedWeight << '\n'
             << "Old signal candidates rejected by new definition: " << nSignalRejectedByDefinition << '\n'
             << "Production signal excluded: " << nSignalProdExcluded << '\n';
   std::cout << "\n========== Zero neutrino MCTruth (events with valid slice) ==========\n";
   for (int i = 0; i < 2; ++i) {
      std::cout << (i == 0 ? "Hyperon sample" : "Production sample")
                << ": non-cosmic slice = " << zeroTruth[i][0]
                << ", cosmic slice = " << zeroTruth[i][1] << '\n';
   }
   std::cout << "These events remain excluded from output.\n";
   std::cout << std::right;
   std::cout<<"========================== POT Info ======================================"<<std::endl;
   std::cout<<"Total POT in Hyperon files = "<<totPotHyperons<<std::endl;
   std::cout<<"Total POT in Production files = "<<totPotProd<<std::endl;
   std::cout<<"Scale factor for Hyperon files = "<<hyperonPotFactor<<std::endl;
   std::cout<<"Scale factor for Production files = "<<prodPotFactor<<std::endl;


}
