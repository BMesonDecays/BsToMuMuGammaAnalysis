#ifndef BsToMuMuGammaAnalysis_RadiativeAnalysis_ObjectSelection_h
#define BsToMuMuGammaAnalysis_RadiativeAnalysis_ObjectSelection_h

// Loose preselection of muons and photons. All preselected objects are stored in the ntuple;
// tighter cuts (MVA, ID) are applied offline. minMVA cuts default to "no cut".

#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/Candidates.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/EnergyScaleMap.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/EGMScaleSmearing.h"
#include "DataFormats/Common/interface/Handle.h"
#include "DataFormats/Common/interface/ValueMap.h"
#include "DataFormats/Common/interface/View.h"
#include "DataFormats/PatCandidates/interface/CompositeCandidate.h"
#include "DataFormats/PatCandidates/interface/PackedCandidate.h"
#include "DataFormats/ParticleFlowCandidate/interface/PFCandidate.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"

#include <vector>

namespace bmmg {

  struct MuonCuts {
    double minPt = 2.0;
    double maxAbsEta = 2.4;
    double minMVA = -99.;
  };

  struct PhotonCuts {
    double minSCEnergy = 1.0;
    double maxAbsSCEta = 2.5;
    double minMVA = -99.;
  };

  struct ConversionCuts {
    double minPt = 0.5;              // pair momentum
    double minVertexProb = 1e-6;
    double momentumError = 0.;       // relative momentum error added to the refitted photon (bremsstrahlung)
  };

  struct TrackCuts {
    double minPt = 0.7;
    double maxAbsEta = 2.5;
  };

  // global or tracker muons with an inner track; mva[i] is the MVA of muons[i]
  // (edm::View: reco::Muon in AOD, pat::Muon in MiniAOD)
  std::vector<SelectedMuon> selectMuons(const edm::View<reco::Muon>& muons, const std::vector<float>& mva,
                                        const TransientTrackBuilder& ttBuilder, const MuonCuts& cuts);

  // photons with a supercluster in the ECAL acceptance; the value maps may be invalid (then -99 / -1)
  std::vector<SelectedPhoton> selectPhotons(const edm::Handle<edm::View<reco::Photon>>& photons,
                                            const edm::Handle<edm::ValueMap<float>>& mva,
                                            const edm::Handle<edm::ValueMap<bool>>& tightId,
                                            const PhotonCuts& cuts);

  // conversions with two opposite-charge tracks and a valid vertex; the e+ e- pair is refitted with a
  // colinearity-constrained vertex fit (SelectedConversion::photon, empty if that fit fails)
  std::vector<SelectedConversion> selectConversions(const std::vector<reco::Conversion>& conversions,
                                                    const TransientTrackBuilder& ttBuilder, const ConversionCuts& cuts);
  // MiniAOD: oniaPhotonCandidates:conversions (pat::CompositeCandidate with the two tracks as userData "track0",
  // "track1"; already selected by OniaPhotonConversionProducer: rho > 1.5 cm, highPurity and generalTracksOnly,
  // compatible inner hits, no shared tracks). The vertex chi2 is not stored: minVertexProb is not applied.
  std::vector<SelectedConversion> selectConversions(const std::vector<pat::CompositeCandidate>& conversions,
                                                    const TransientTrackBuilder& ttBuilder, const ConversionCuts& cuts);

  // energy-scale correction of the conversions: s from the map at the photon pt and eta; sets energyScale,
  // p4Corr = p4 / s and photonCorr (the refitted photon with the momentum / s). Without it (selectConversions
  // alone) p4Corr = p4, photonCorr = photon and energyScale = 1.
  void applyConversionScale(std::vector<SelectedConversion>& conversions, const EnergyScaleMap& map);

  // energy corrections of the photons: EGM scale (data) / smearing (MC) factor f (egm, may be null) and the residual
  // correction k (map, EnergyScaleMap::kPhoton, may be null; k at the original pt and supercluster eta, as derived).
  // Sets the egm* fields, energyScale = k and correctedPhoton, a copy with the energy of its candidate P4 type (and
  // the P4) multiplied by f / k. Its energy uncertainty is sigma * f / k with sigma = the regression uncertainty, and
  // with smearInError (and egm) sqrt(sigma^2 + (smear E)^2): the data resolution is worse than the MC regression
  // uncertainty by the EGM smearing. Nothing is done if both egm and map are null.
  void correctPhotons(std::vector<SelectedPhoton>& photons, const EGMScaleSmearing* egm, const EnergyScaleMap* map,
                      unsigned run, uint64_t event, const EcalRecHitCollection& ebHits,
                      const EcalRecHitCollection& eeHits, bool smearInError);

  // high-purity tracks for the kaon legs, excluding the inner tracks of the selected muons;
  // "tracks" must outlive the result (SelectedTrack points to its elements)
  std::vector<SelectedTrack> selectKaonTracks(const std::vector<reco::Track>& tracks,
                                              const std::vector<SelectedMuon>& muons,
                                              const TransientTrackBuilder& ttBuilder, const TrackCuts& cuts);

  // ---- format-dependent track lists ----
  // AOD: the tracks of each primary vertex fit
  std::vector<PVTrack> pvTracksFromVertices(const std::vector<reco::Vertex>& pvs);
  // MiniAOD: packed candidates and lost tracks with track details that were used in the fit of their PV
  std::vector<PVTrack> pvTracksFromPacked(const std::vector<pat::PackedCandidate>& packed,
                                          const std::vector<pat::PackedCandidate>& lost);
  // MiniAOD: pseudo-tracks of all charged packed candidates and lost tracks with track details
  std::vector<reco::Track> tracksFromPacked(const std::vector<pat::PackedCandidate>& packed,
                                            const std::vector<pat::PackedCandidate>& lost);

  // ---- isolation inputs ----
  // PF photons and neutral hadrons with pt > minPt (AOD: particleFlow, MiniAOD: packedPFCandidates)
  std::vector<NeutralParticle> neutralsFromPF(const std::vector<reco::PFCandidate>& pf, double minPt);
  std::vector<NeutralParticle> neutralsFromPacked(const std::vector<pat::PackedCandidate>& packed, double minPt);
  // photon footprints (SelectedPhoton::footprint): the PF candidates of each photon, as keys into the PF collection
  // with product id pfId. AOD: the particleBasedIsolation value map; MiniAOD: pat::Photon::associatedPackedPFCandidates
  void setPhotonFootprints(std::vector<SelectedPhoton>& photons, const edm::Handle<edm::View<reco::Photon>>& handle,
                           const edm::ValueMap<std::vector<reco::PFCandidateRef>>& footprints, edm::ProductID pfId);
  void setPhotonFootprints(std::vector<SelectedPhoton>& photons, edm::ProductID packedId);

}  // namespace bmmg

#endif
