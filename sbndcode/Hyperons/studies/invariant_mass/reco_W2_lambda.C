#define reco_W2_lambda_cxx
#include "reco_W2_lambda.h"

#include <TLorentzVector.h>
#include <TVector3.h>
#include <TH1D.h>
#include <TCanvas.h>
#include <TFile.h>
#include <TLegend.h>
#include <algorithm>
#include <array>
#include <iomanip>
#include <cmath>
#include <iostream>
#include <vector>
#include <stdexcept>

namespace {
constexpr double kProtonMass = 0.938272;
constexpr double kPionMass = 0.139570;
constexpr double kLambdaMass = 1.115683;

bool validVector(const TVector3& v)
{
    return std::isfinite(v.X()) && std::isfinite(v.Y()) &&
           std::isfinite(v.Z()) && std::abs(v.X()) < 1000 &&
           std::abs(v.Y()) < 1000 && std::abs(v.Z()) < 1000;
}
}

double reco_W2_lambda::GetInvariantMass(
    const TVector3& pionMomentum,
    const TVector3& protonMomentum)
{
    TLorentzVector pionP4, protonP4;
    pionP4.SetVectM(pionMomentum, kPionMass);
    protonP4.SetVectM(protonMomentum, kProtonMass);
    return (pionP4 + protonP4).M();
}

void reco_W2_lambda::Loop()
{
    if (!fChain) return;

    TH1D hDirect("hTrueLambdaMassDirect", "True parent;Mass (GeV/c^{2});Events", 100, 1.10, 1.13);
    TH1D hIndirect("hTrueLambdaMassIndirect", "True daughters;Mass (GeV/c^{2});Events", 100, 1.10, 1.13);
    TH1D hHypothesis("hTrueLambdaMassHypothesis", "True momenta, nominal daughter masses;Mass (GeV/c^{2});Events", 100, 1.10, 1.13);
    TH1D hClosure("hTruthClosure", "Truth closure;M_{p#pi}-M_{#Lambda,end} (MeV/c^{2});Events", 200, -1, 1);
    TH1D hHybrid("hHybridLambdaMass", "True momentum magnitudes, reco start directions;Mass (GeV/c^{2});Events", 150, 1.05, 1.5);
    TH1D hHybridTruth("hHybridTruthReference", "True mass for hybrid subsample;Mass (GeV/c^{2});Events", 150, 1.05, 1.5);
    TH1D hHybridResidual("hHybridResidual", "Angular contribution;M_{hybrid}-M_{true,hyp} (MeV/c^{2});Events", 200, -200, 200);
    TH1D hProtonAngle("hProtonAngle", "Proton direction residual;Angle (degrees);Events", 90, 0, 180);
    TH1D hPionAngle("hPionAngle", "Pion direction residual;Angle (degrees);Events", 90, 0, 180);
    TH1D hSwapped("hTrueSwappedMass", "Swapped masses, true momenta;Mass (GeV/c^{2});Events", 150, 1.05, 1.5);

    std::vector<TH1D*> histograms = {&hDirect, &hIndirect, &hHypothesis,
        &hClosure, &hHybrid, &hHybridTruth, &hHybridResidual,
        &hProtonAngle, &hPionAngle, &hSwapped};
    for (auto* h : histograms) h->SetDirectory(nullptr);

    Long64_t nSignal = 0, nTopologyMismatch = 0, nTruth = 0;
    Long64_t nBadTruth = 0, nAmbiguousDecay = 0, nMatched = 0;
    Long64_t nHybrid = 0, nThreeTracks = 0, nLengthEvaluable = 0;
    Long64_t nLengthCorrect = 0, nUnreadable = 0;
    Long64_t nBadReco = 0, nSliceDisagree = 0, nProtonMatched = 0, nPionMatched = 0;
    Long64_t nRanked = 0, nBothDaughtersRanked = 0, nFullCorrect = 0;
    Long64_t nThreeFlag = 0, nThreeKeyHasTrack = 0;
    Long64_t nProtonAngle = 0, nPionAngle = 0;
    std::array<std::array<Long64_t, 3>, 3> rankPDG{}, rankSignal{};
    std::array<std::array<double, 3>, 3> rankWeight{};
    Long64_t nProtonEither = 0, nPionEither = 0;
    double sumRankedW = 0;
    double sumSignalW = 0, sumHybridW = 0;

    const Long64_t nentries = fChain->GetEntries();
    for (Long64_t jentry = 0; jentry < nentries; ++jentry) {
        if (LoadTree(jentry) < 0) break;
        if (GetEntry(jentry) <= 0) { ++nUnreadable; continue; }
        if (nTracks != 3 || nShowers != 1) { ++nTopologyMismatch; continue; }
        if (sampleType != 0) continue;
        ++nSignal;
        sumSignalW += eventWeight;

        // Identify a unique Sigma0 -> Lambda -> proton + pi- chain.
        if (!truePDG || !trueTrackID || !trueMotherTrackID ||
            !trueMotherPDG || !trueMCTruthIndex || !truePx || !truePy ||
            !truePz || !trueE || !trueEndPx || !trueEndPy ||
            !trueEndPz || !trueEndE) { ++nBadTruth; continue; }
        const auto n = truePDG->size();
        if (trueTrackID->size() != n || trueMotherTrackID->size() != n ||
            trueMotherPDG->size() != n || trueMCTruthIndex->size() != n ||
            truePx->size() != n || truePy->size() != n || truePz->size() != n ||
            trueE->size() != n || trueEndPx->size() != n || trueEndPy->size() != n ||
            trueEndPz->size() != n || trueEndE->size() != n || chosenTruthIdx < 0) {
            ++nBadTruth; continue;
        }
        int lambdaIdx = -1, protonIdx = -1, pionIdx = -1;
        int nChains = 0;
        for (size_t l = 0; l < n; ++l) {
            if (truePDG->at(l) != 3122 || trueMotherPDG->at(l) != 3212 ||
                trueMCTruthIndex->at(l) != chosenTruthIdx) continue;
            int p = -1, pi = -1, np = 0, npi = 0;
            for (size_t i = 0; i < n; ++i) {
                if (trueMCTruthIndex->at(i) != chosenTruthIdx ||
                    trueMotherTrackID->at(i) != trueTrackID->at(l)) continue;
                if (truePDG->at(i) == 2212) { p = i; ++np; }
                if (truePDG->at(i) == -211) { pi = i; ++npi; }
            }
            if (np == 1 && npi == 1) {
                lambdaIdx = l; protonIdx = p; pionIdx = pi; ++nChains;
            }
        }
        if (nChains != 1) { ++nAmbiguousDecay; continue; }

        auto truthP4 = [&](int i) {
            return TLorentzVector(truePx->at(i), truePy->at(i),
                                  truePz->at(i), trueE->at(i));
        };
        const auto lambdaP4 = truthP4(lambdaIdx);
        const auto protonP4 = truthP4(protonIdx);
        const auto pionP4 = truthP4(pionIdx);
        const TLorentzVector lambdaEndP4(trueEndPx->at(lambdaIdx),
            trueEndPy->at(lambdaIdx), trueEndPz->at(lambdaIdx), trueEndE->at(lambdaIdx));
        auto validP4 = [](const TLorentzVector& v) {
            return validVector(v.Vect()) && std::isfinite(v.E()) &&
                   v.E() > 0 && v.E() < 1000 && v.M2() > 0;
        };
        if (!validP4(lambdaP4) || !validP4(protonP4) || !validP4(pionP4)) {
            ++nBadTruth; continue;
        }
        const double indirectMass = (protonP4 + pionP4).M();
        const double hypothesisMass = GetInvariantMass(pionP4.Vect(), protonP4.Vect());
        ++nTruth;
        hDirect.Fill(lambdaP4.M());
        hIndirect.Fill(indirectMass);
        hHypothesis.Fill(hypothesisMass);
        hSwapped.Fill(GetInvariantMass(protonP4.Vect(), pionP4.Vect()));
        if (validP4(lambdaEndP4)) hClosure.Fill(1000 * (indirectMass - lambdaEndP4.M()));

        // Compare stored slice flag with the selected slice key.
        if (!pfpHasUniqueTrack || !pfpHasTrack || !pfpIsNuSlice ||
            !pfpSliceKey || !sliceKey || !pfpTrueTrackID || !pfpTruePDG ||
            !pfpTrackLength || !pfpTrackStartDirX || !pfpTrackStartDirY ||
            !pfpTrackStartDirZ || nuSliceIdx < 0 ||
            static_cast<size_t>(nuSliceIdx) >= sliceKey->size()) {
            ++nBadReco; continue;
        }
        const auto m = pfpHasUniqueTrack->size();
        if (pfpHasTrack->size() != m || pfpIsNuSlice->size() != m ||
            pfpSliceKey->size() != m || pfpTrueTrackID->size() != m ||
            pfpTruePDG->size() != m || pfpTrackLength->size() != m ||
            pfpTrackStartDirX->size() != m || pfpTrackStartDirY->size() != m ||
            pfpTrackStartDirZ->size() != m) { ++nBadReco; continue; }
        const int selectedKey = sliceKey->at(nuSliceIdx);
        std::vector<int> tracks;
        int nFlag = 0, nKeyHasTrack = 0;
        bool sliceDisagree = false;
        for (size_t i = 0; i < m; ++i) {
            const bool byKey = pfpSliceKey->at(i) == selectedKey;
            const bool byFlag = pfpIsNuSlice->at(i) == 1;
            if (byKey != byFlag) sliceDisagree = true;
            if (byFlag && pfpHasUniqueTrack->at(i) == 1) ++nFlag;
            if (byKey && pfpHasTrack->at(i) == 1) ++nKeyHasTrack;
            if (byKey && pfpHasUniqueTrack->at(i) == 1) tracks.push_back(i);
        }
        if (sliceDisagree) ++nSliceDisagree;
        if (nFlag == 3) ++nThreeFlag;
        if (nKeyHasTrack == 3) ++nThreeKeyHasTrack;
        if (tracks.size() == 3) ++nThreeTracks;

        int recoP = -1, recoPi = -1, np = 0, npi = 0;
        for (int i : tracks) {
            if (pfpTrueTrackID->at(i) == trueTrackID->at(protonIdx)) { recoP = i; ++np; }
            if (pfpTrueTrackID->at(i) == trueTrackID->at(pionIdx)) { recoPi = i; ++npi; }
        }
        if (np == 1) ++nProtonMatched;
        if (npi == 1) ++nPionMatched;
        const bool bothMatched = np == 1 && npi == 1 && recoP != recoPi;
        if (bothMatched) ++nMatched;

        // Rank all evaluable triplets, independently of daughter matching.
        bool validLengths = tracks.size() == 3;
        for (int i : tracks) {
            const double length = pfpTrackLength->at(i);
            if (!std::isfinite(length) || length <= 0) validLengths = false;
        }
        if (validLengths) {
            std::stable_sort(tracks.begin(), tracks.end(), [&](int a, int b) {
                return pfpTrackLength->at(a) > pfpTrackLength->at(b);
            });
            if (pfpTrackLength->at(tracks[0]) != pfpTrackLength->at(tracks[1]) &&
                pfpTrackLength->at(tracks[1]) != pfpTrackLength->at(tracks[2])) {
                ++nRanked;
                sumRankedW += eventWeight;
                for (int r = 0; r < 3; ++r) {
                    const int i = tracks[r];
                    const int pdg = pfpTruePDG->at(i);
                    const int id = pfpTrueTrackID->at(i);
                    const bool species[3] = {pdg == -13, pdg == 2212, pdg == -211};
                    bool signalMuon = false;
                    for (size_t t = 0; t < n; ++t) {
                        if (trueTrackID->at(t) == id && truePDG->at(t) == -13 &&
                            trueMCTruthIndex->at(t) == chosenTruthIdx &&
                            trueIsPrimary && trueIsPrimary->size() == n &&
                            trueIsPrimary->at(t) == 1) signalMuon = true;
                    }
                    const bool exact[3] = {signalMuon, id == trueTrackID->at(protonIdx),
                                           id == trueTrackID->at(pionIdx)};
                    for (int c = 0; c < 3; ++c) {
                        if (species[c]) { ++rankPDG[r][c]; rankWeight[r][c] += eventWeight; }
                        if (exact[c]) ++rankSignal[r][c];
                    }
                }
                if (pfpTruePDG->at(tracks[1]) == 2212 || pfpTruePDG->at(tracks[2]) == 2212) ++nProtonEither;
                if (pfpTruePDG->at(tracks[1]) == -211 || pfpTruePDG->at(tracks[2]) == -211) ++nPionEither;
                if (bothMatched) {
                    ++nLengthEvaluable;
                    if ((tracks[1] == recoP && tracks[2] == recoPi) ||
                        (tracks[1] == recoPi && tracks[2] == recoP)) ++nBothDaughtersRanked;
                    if (tracks[1] == recoPi && tracks[2] == recoP) {
                        ++nLengthCorrect;
                        if (pfpTruePDG->at(tracks[0]) == -13) ++nFullCorrect;
                    }
                }
            }
        }

        // Individual angular studies do not require the other daughter.
        auto startDirection = [&](int i) {
            return TVector3(pfpTrackStartDirX->at(i), pfpTrackStartDirY->at(i),
                            pfpTrackStartDirZ->at(i));
        };
        auto validDirection = [](const TVector3& d) {
            return validVector(d) && std::abs(d.Mag() - 1.0) <= 0.1;
        };
        constexpr double radToDeg = 180.0 / 3.141592653589793;
        TVector3 pDir, piDir;
        bool goodP = false, goodPi = false;
        if (np == 1) {
            pDir = startDirection(recoP);
            goodP = validDirection(pDir) && protonP4.P() > 0;
            if (goodP) { hProtonAngle.Fill(pDir.Angle(protonP4.Vect()) * radToDeg); ++nProtonAngle; }
        }
        if (npi == 1) {
            piDir = startDirection(recoPi);
            goodPi = validDirection(piDir) && pionP4.P() > 0;
            if (goodPi) { hPionAngle.Fill(piDir.Angle(pionP4.Vect()) * radToDeg); ++nPionAngle; }
        }
        if (!bothMatched || !goodP || !goodPi) continue;
        const double hybridMass = GetInvariantMass(piDir.Unit() * pionP4.P(),
                                                   pDir.Unit() * protonP4.P());
        hHybrid.Fill(hybridMass);
        hHybridTruth.Fill(hypothesisMass);
        hHybridResidual.Fill(1000 * (hybridMass - hypothesisMass));
        ++nHybrid;
        sumHybridW += eventWeight;
    }

    std::cout << "\n=== Lambda invariant mass diagnostics ===\n"
              << "Signal events: " << nSignal << " (sumW=" << sumSignalW << ")\n"
              << "Unreadable entries: " << nUnreadable << '\n'
              << "Topology mismatches (all samples): " << nTopologyMismatch << '\n'
              << "Missing or ambiguous decay chains: " << nAmbiguousDecay << '\n'
              << "Invalid truth records: " << nBadTruth << '\n'
              << "Valid truth decays: " << nTruth << '\n'
              << "Three unique nu-slice track PFPs by slice key (valid truth subset): " << nThreeTracks << '\n'
              << "Both daughters uniquely matched: " << nMatched << '\n'
              << "Length assignment correct: " << nLengthCorrect << " / " << nLengthEvaluable << '\n'
              << "Valid hybrid masses: " << nHybrid << " (sumW=" << sumHybridW << ")\n";

    std::cout << "\n=== Track collection and rank diagnostics ===\n"
              << "Invalid reco records: " << nBadReco << '\n'
              << "Events with slice flag/key disagreement: " << nSliceDisagree << '\n'
              << "Exactly 3 tracks (slice flag + unique): " << nThreeFlag << '\n'
              << "Exactly 3 tracks (slice key + has track): " << nThreeKeyHasTrack << '\n'
              << "Exactly 3 tracks (slice key + unique): " << nThreeTracks << '\n'
              << "Unique proton matches: " << nProtonMatched << '\n'
              << "Unique pion matches: " << nPionMatched << '\n'
              << "Valid proton/pion angles: " << nProtonAngle << " / " << nPionAngle << '\n'
              << "Rankable triplets: " << nRanked << " (sumW=" << sumRankedW << ")\n";
    const char* ranks[] = {"Longest", "Second", "Third"};
    const char* species[] = {"mu+", "proton", "pi-"};
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            std::cout << ranks[r] << " -> " << species[c] << ": "
                      << rankPDG[r][c] << " / " << nRanked
                      << " (exact signal particle: " << rankSignal[r][c]
                      << ", sumW=" << rankWeight[r][c] << ")\n";
        }
    }
    std::cout << "Proton in either shorter rank: " << nProtonEither << " / " << nRanked << '\n'
              << "Pion in either shorter rank: " << nPionEither << " / " << nRanked << '\n'
              << "Both exact daughters in shorter ranks: " << nBothDaughtersRanked << " / " << nLengthEvaluable << '\n'
              << "Fixed daughter order + mu+ PDG: " << nFullCorrect << " / " << nRanked << '\n';

    TCanvas cTruth("cTruth", "Truth validation", 1200, 800);
    cTruth.Divide(2, 2);
    cTruth.cd(1); hDirect.Draw("hist");
    cTruth.cd(2); hIndirect.Draw("hist");
    cTruth.cd(3); hHypothesis.Draw("hist");
    cTruth.cd(4); hClosure.Draw("hist");
    cTruth.SaveAs("lambda_truth_validation.png");

    TCanvas cHybrid("cHybrid", "Angular reconstruction study", 1200, 800);
    cHybrid.Divide(2, 2);
    cHybrid.cd(1);
    hHybrid.SetLineColor(kBlue);
    hHybridTruth.SetLineColor(kRed);
    hHybrid.SetMaximum(1.15 * std::max(1.0, std::max(hHybrid.GetMaximum(), hHybridTruth.GetMaximum())));
    hHybrid.Draw("hist"); hHybridTruth.Draw("hist same");
    TLegend legend(0.55, 0.70, 0.89, 0.89);
    legend.AddEntry(&hHybrid, "Hybrid", "l");
    legend.AddEntry(&hHybridTruth, "Truth (same events)", "l");
    legend.Draw();
    cHybrid.cd(2); hHybridResidual.Draw("hist");
    cHybrid.cd(3); hProtonAngle.Draw("hist");
    cHybrid.cd(4); hPionAngle.Draw("hist");
    cHybrid.SaveAs("lambda_angular_validation.png");

    TFile output("lambda_invariant_mass.root", "RECREATE");
    if (output.IsZombie()) throw std::runtime_error("Cannot create histogram output");
    output.cd();
    for (auto* h : histograms) {
        h->Write();
        std::cout << h->GetName() << ": entries=" << h->GetEntries()
                  << ", underflow=" << h->GetBinContent(0)
                  << ", overflow=" << h->GetBinContent(h->GetNbinsX() + 1) << '\n';
    }
    output.Close();
}
