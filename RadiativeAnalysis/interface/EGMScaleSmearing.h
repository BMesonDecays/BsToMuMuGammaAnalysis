#ifndef BsToMuMuGammaAnalysis_RadiativeAnalysis_EGMScaleSmearing_h
#define BsToMuMuGammaAnalysis_RadiativeAnalysis_EGMScaleSmearing_h

// EGM photon energy scale (data) and smearing (MC) for 2022, from the EGM POG correctionlib files
// (jsonpog-integration POG/EGM/2022_Summer22{,EE}/photonSS_EtDependent.json.gz; twiki EgammSFandSSRun3):
//   data: E -> E * scale(run, eta_SC, r9, |eta_SC|, pt, seedGain)   (compound EGMScale_Compound_Pho_<era>)
//   MC:   E -> E * (1 + sigma * g), g ~ N(0, 1), sigma = smear(pt, r9, |eta_SC|) (EGMSmearAndSyst_PhoPTsplit_<era>)
// The era of data is given by the run (pre-EE: run < firstPostEERun). The MC (Run3Summer22, pre-EE conditions only)
// stands for both eras: each event is assigned to pre-EE with probability mcPreEEFraction (the luminosity
// fraction), by a hash of the event number, so the result does not depend on the job splitting. g is a hash of
// (event, photon index, seed): reproducible.
// EGM caveat: the corrections are derived above ~20 GeV; their first pt bin is 0-40 GeV, i.e. our 10-20 GeV photons
// get the value of that bin (an extrapolation). The data are 2022 PromptReco (C-G); the corrections are for the
// 22Sep2023 ReReco of C-E and Prompt F-G.

#include "DataFormats/EgammaCandidates/interface/Photon.h"
#include "DataFormats/EcalRecHit/interface/EcalRecHitCollections.h"

#include <cstdint>
#include <memory>
#include <string>

namespace correction {
  class CorrectionSet;
  class Correction;
  class CompoundCorrection;
}  // namespace correction

namespace bmmg {

  class EGMScaleSmearing {
  public:
    struct Config {
      std::string preEEFile, postEEFile;   // photonSS_EtDependent.json(.gz) of 2022_Summer22 and 2022_Summer22EE
      std::string preEETag = "2022preEE", postEETag = "2022postEE";
      unsigned firstPostEERun = 359022;     // first run of 2022E
      double mcPreEEFraction = 0.23;        // MC: fraction of the events with the pre-EE smearing (luminosity, C+D / C-G)
      uint64_t seed = 12345;                // MC: seed of the Gaussian numbers
    };

    struct Result {
      double factor = 1.;        // applied to the energy: scale (data) or 1 + smear * g (MC)
      double scaleErr = 0.;      // relative scale uncertainty (escale), to vary the MC energy by (1 +- scaleErr)
      double smear = 0.;         // relative smearing sigma (also in data: the resolution not in the regression error)
      double smearErr = 0.;      // uncertainty of smear (esmear)
      int seedGain = 12;
      int postEE = 0;            // era used: 0 pre-EE, 1 post-EE
    };

    EGMScaleSmearing(const Config& config, bool isMC);
    ~EGMScaleSmearing();

    // corrections of a photon; photonIndex: index of the photon in the event (for the MC random number)
    Result evaluate(const reco::Photon& photon, int seedGain, unsigned run, uint64_t event, int photonIndex) const;

    // gain of the seed crystal (12, 6 or 1, from the rechit flags; 12 if the rechit is not found)
    static int seedGain(const reco::Photon& photon, const EcalRecHitCollection& eb, const EcalRecHitCollection& ee);

    // deterministic uniform number in [0, 1) and standard normal number from 64-bit keys
    static double uniform(uint64_t a, uint64_t b, uint64_t c);
    static double gaussian(uint64_t a, uint64_t b, uint64_t c);

  private:
    struct Era {
      std::unique_ptr<correction::CorrectionSet> set;
      std::shared_ptr<const correction::CompoundCorrection> scale;
      std::shared_ptr<const correction::Correction> smear;
    };
    Era load(const std::string& path, const std::string& tag) const;

    Config config_;
    bool isMC_;
    Era preEE_, postEE_;
  };

}  // namespace bmmg

#endif
