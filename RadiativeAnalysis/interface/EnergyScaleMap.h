#ifndef BsToMuMuGammaAnalysis_RadiativeAnalysis_EnergyScaleMap_h
#define BsToMuMuGammaAnalysis_RadiativeAnalysis_EnergyScaleMap_h

// Photon energy-scale map, E_reco = s * E_true at the peak, read from the JSON ScaleMap of the analysis scripts.
// The correction of a photon is p -> p / s. Two kinds:
//  - kConversion: converted photons, measured with chi_c -> J/psi gamma(conv) by analysis/scripts/conv_scale.py
//    (report.md 2026-11-22). Variables pt_est and abs(conv_eta); binned in the TRUE photon pt, so the lookup of a
//    reconstructed photon iterates once (scale()). Bins without a measurement are already filled in the JSON.
//  - kPhoton: residual correction of the ECAL photons (energy()) from the signal MC, analysis/scripts/photon_scale.py
//    (report.md 2026-11-29). Variables pho_pt and abs(pho_scEta); binned in the RECONSTRUCTED pt, no iteration.
// The lookup uses the bin values, clamped to the outer bins (no interpolation).

#include <string>
#include <vector>

namespace bmmg {

  class EnergyScaleMap {
  public:
    enum Kind { kConversion, kPhoton };

    // reads the JSON file; throws cms::Exception if it is not a 2D map in the variables of `kind`
    EnergyScaleMap(const std::string& path, Kind kind);

    // s in the bin of the pt (true pt for kConversion, reconstructed pt for kPhoton) and |eta|
    double scaleAt(double pt, double absEta) const;
    // s of a reconstructed photon (eta: of the conversion, of the supercluster for kPhoton);
    // kConversion: the map at pt_reco / s (one iteration, the map is binned in the true pt)
    double scale(double ptReco, double eta) const;

    Kind kind() const { return kind_; }
    const std::vector<double>& ptEdges() const { return ptEdges_; }
    const std::vector<double>& absEtaEdges() const { return etaEdges_; }
    const std::string& path() const { return path_; }

  private:
    std::string path_;
    Kind kind_;
    std::vector<double> ptEdges_, etaEdges_;
    std::vector<double> scale_;   // [ipt * n_eta + ieta]
  };

}  // namespace bmmg

#endif
