#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/EGMScaleSmearing.h"

#include "DataFormats/EcalDetId/interface/EcalSubdetector.h"
#include "FWCore/Utilities/interface/Exception.h"

#include "correction.h"

#include <cmath>

namespace bmmg {

  namespace {
    // splitmix64 finaliser: a well-mixed 64-bit hash
    uint64_t mix(uint64_t x) {
      x += 0x9e3779b97f4a7c15ULL;
      x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
      x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
      return x ^ (x >> 31);
    }
    uint64_t hash3(uint64_t a, uint64_t b, uint64_t c) { return mix(mix(mix(a) ^ b) ^ c); }
    double toUnit(uint64_t h) { return (h >> 11) * 0x1.0p-53; }   // [0, 1)
  }  // namespace

  double EGMScaleSmearing::uniform(uint64_t a, uint64_t b, uint64_t c) { return toUnit(hash3(a, b, c)); }

  double EGMScaleSmearing::gaussian(uint64_t a, uint64_t b, uint64_t c) {
    // Box-Muller with two independent uniforms
    const double u1 = 1. - toUnit(hash3(a, b, c));   // (0, 1]
    const double u2 = toUnit(hash3(a, b, c ^ 0x5bd1e995ULL));
    return std::sqrt(-2. * std::log(u1)) * std::cos(2. * M_PI * u2);
  }

  EGMScaleSmearing::Era EGMScaleSmearing::load(const std::string& path, const std::string& tag) const {
    Era e;
    try {
      e.set = correction::CorrectionSet::from_file(path);
      const std::string scaleName = "EGMScale_Compound_Pho_" + tag, smearName = "EGMSmearAndSyst_PhoPTsplit_" + tag;
      e.scale = e.set->compound().at(scaleName);
      e.smear = e.set->at(smearName);
    } catch (const std::exception& ex) {
      throw cms::Exception("EGMScaleSmearing") << path << " (" << tag << "): " << ex.what();
    }
    return e;
  }

  EGMScaleSmearing::EGMScaleSmearing(const Config& config, bool isMC)
      : config_(config),
        isMC_(isMC),
        preEE_(load(config.preEEFile, config.preEETag)),
        postEE_(load(config.postEEFile, config.postEETag)) {}

  EGMScaleSmearing::~EGMScaleSmearing() = default;

  int EGMScaleSmearing::seedGain(const reco::Photon& photon, const EcalRecHitCollection& eb,
                                 const EcalRecHitCollection& ee) {
    const auto sc = photon.superCluster();
    if (sc.isNull() || sc->seed().isNull() || !sc->seed().isAvailable()) return 12;
    const DetId id = sc->seed()->seed();
    const EcalRecHitCollection& hits = id.subdetId() == EcalBarrel ? eb : ee;
    const auto it = hits.find(id);
    if (it == hits.end()) return 12;
    if (it->checkFlag(EcalRecHit::kHasSwitchToGain1)) return 1;
    if (it->checkFlag(EcalRecHit::kHasSwitchToGain6)) return 6;
    return 12;
  }

  EGMScaleSmearing::Result EGMScaleSmearing::evaluate(const reco::Photon& photon, int seedGain, unsigned run,
                                                      uint64_t event, int photonIndex) const {
    Result r;
    r.seedGain = seedGain;
    r.postEE = isMC_ ? (uniform(event, config_.seed, 0x45524121ULL) >= config_.mcPreEEFraction)
                     : (run >= config_.firstPostEERun);
    const Era& era = r.postEE ? postEE_ : preEE_;
    const double eta = photon.superCluster()->eta(), absEta = std::abs(eta);
    const double r9 = photon.full5x5_r9(), pt = photon.pt();
    r.smear = era.smear->evaluate({std::string("smear"), pt, r9, absEta});
    r.smearErr = era.smear->evaluate({std::string("esmear"), pt, r9, absEta});
    r.scaleErr = era.smear->evaluate({std::string("escale"), pt, r9, absEta});
    if (isMC_) {
      r.factor = 1. + r.smear * gaussian(event, static_cast<uint64_t>(photonIndex), config_.seed);
    } else {
      r.factor = era.scale->evaluate(
          {std::string("scale"), static_cast<double>(run), eta, r9, absEta, pt, static_cast<double>(seedGain)});
    }
    if (!std::isfinite(r.factor) || r.factor <= 0.)
      throw cms::Exception("EGMScaleSmearing") << "bad correction " << r.factor << " for pt " << pt << " eta " << eta;
    return r;
  }

}  // namespace bmmg
