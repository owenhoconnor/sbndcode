#ifndef HYPERONS_PID_UTILS_H
#define HYPERONS_PID_UTILS_H
#include <array>
#include <cmath>
#include <string>
#include <stdexcept>
#include "Rtypes.h"
namespace PID {

constexpr int kNPlanes = 3;
enum Species { Proton, Muon, Pion, Kaon, Electron, Other, Unmatched, NSpecies };
enum Observable { Chi2Proton, Chi2Muon, Chi2Pion, Chi2Kaon, PIDA, NObservables };
inline const std::array<std::string, NSpecies> speciesNames = {"Proton", "Muon", "Pion", "Kaon", "Electron", "Other", "Unmatched"};
inline const std::array<int, NSpecies> colours = {kAzure+1, kGreen+2, kOrange+7, kViolet+1, kRed-4, kGray+1, kGray};
inline const std::array<std::string, NObservables> observableNames = {"Chi2Proton", "Chi2Muon", "Chi2Pion", "Chi2Kaon", "PIDA"};
inline const std::array<double, NObservables> maxima = {500., 100., 150., 300., 40.};
inline Species GetSpecies(int pdg, bool matched) {
    if (!matched) return Unmatched;
    switch (std::abs(pdg)) {
        case 2212: return Proton;
        case 13: return Muon;
        case 211: return Pion;
        case 321: return Kaon;
        case 11: return Electron;
        default: return Other;
    }
}
// Verify against eventClassification's enum before production use.
enum Sample { Signal = 0, Hyperon = 1, Beam = 2, Dirt = 3, Cosmic = 4 };
inline bool AcceptEvent(int sample, const std::string& mode) {
    if (sample < Signal || sample > Cosmic) throw std::runtime_error("Unknown sampleType");
    if (mode == "inclusive") return sample == Signal || sample == Hyperon || sample == Beam;
    if (mode == "signal") return sample == Signal;
    if (mode == "preselected") return true;
    throw std::runtime_error("Unknown study mode: " + mode);
}
}
#endif

