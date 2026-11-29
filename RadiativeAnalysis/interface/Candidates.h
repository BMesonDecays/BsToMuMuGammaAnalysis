#ifndef BsToMuMuGammaAnalysis_RadiativeAnalysis_Candidates_h
#define BsToMuMuGammaAnalysis_RadiativeAnalysis_Candidates_h

// Plain data structures passed between the components of the new analyzer.
// Indices: mu*/photon/dimuon fields index the vectors of selected objects / dimuons of the
// event (the same order as in the ntuple), "index" fields index the input collections.

#include "DataFormats/MuonReco/interface/Muon.h"
#include "DataFormats/EgammaCandidates/interface/Photon.h"
#include "DataFormats/EgammaCandidates/interface/Conversion.h"
#include "DataFormats/TrackReco/interface/Track.h"
#include "DataFormats/Candidate/interface/Candidate.h"
#include "DataFormats/GeometryVector/interface/GlobalPoint.h"
#include "DataFormats/GeometryCommonDetAlgo/interface/GlobalError.h"
#include "TrackingTools/TransientTrack/interface/TransientTrack.h"
#include "RecoVertex/KinematicFitPrimitives/interface/RefCountedKinematicParticle.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/MMGVertexFit.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/Constants.h"

#include <memory>
#include <optional>
#include <vector>

namespace bmmg {

  struct SelectedMuon {
    int index = -1;                     // index in the muon collection
    const reco::Muon* muon = nullptr;
    float mva = -99.f;                  // Run-3 soft-muon MVA
    reco::TransientTrack track;         // inner track (kinParticle points to it: do not copy the muon and use the copy's particle)
    std::optional<RefCountedKinematicParticle> kinParticle;   // for the kinematic fit
  };

  struct SelectedPhoton {
    int index = -1;                     // index in the photon collection
    const reco::Photon* photon = nullptr;
    float mva = -99.f;                  // photon MVA (ValueMap), -99 if not available
    int tightId = -1;                   // cut-based tight ID (ValueMap), -1 if not available
    std::vector<int> footprint;         // keys of the PF candidates of the photon (sorted; see NeutralParticle::key)
    // energy corrections (correctPhotons): the photon with the energy * egmFactor / energyScale, used by the
    // candidates (pre-fit mass, kinematic fit); the selection, the photon MVA and the pho_* branches use the original
    float energyScale = 1.f;            // residual correction k (EnergyScaleMap kPhoton)
    float egmFactor = 1.f;              // EGM scale (data) or 1 + smearing (MC); 1 without EGMScaleSmearing
    float egmScaleErr = 0.f, egmSmear = 0.f, egmSmearErr = 0.f;   // relative EGM uncertainties and smearing sigma
    int egmPostEE = -1;                 // EGM era used: 0 pre-EE, 1 post-EE, -1 none
    int seedGain = -1;                  // gain of the seed crystal (12, 6, 1); -1 if not evaluated
    std::shared_ptr<const reco::Photon> correctedPhoton;   // null: no correction
    const reco::Photon& corrected() const { return correctedPhoton ? *correctedPhoton : *photon; }
  };

  // neutral PF candidate (photon or neutral hadron) for the isolation
  struct NeutralParticle {
    float pt = 0.f, eta = 0.f, phi = 0.f;
    int key = -1;                       // index in the PF candidate collection (particleFlow / packedPFCandidates)
  };

  struct DimuonCandidate {
    int mu1 = -1, mu2 = -1;             // selected muons; mu1 has positive charge
    reco::Candidate::LorentzVector p4;
    bool vtxValid = false;
    float vtxProb = -1.f, vtxChi2 = -1.f, vtxNdof = -1.f;
    GlobalPoint vtx;
    GlobalError vtxErr;
    float lxyBS = -1.f, lxyBSErr = -1.f, cosAlphaBS = -2.f;   // transverse w.r.t. the beam spot
    float dca = -1.f;                   // 3D distance of the points of closest approach in r-phi of the two tracks
    float deltaR = -1.f;
    int isCowboy = -1;
    int resonance = kNonResonant;       // DimuonResonance
  };

  // flight distance, pointing and proper decay length of a candidate w.r.t. a primary vertex
  struct FlightInfo {
    float l3d = -1.f, l3dErr = -1.f, lxy = -1.f, lxyErr = -1.f;
    float cosAlpha3D = -2.f, cosAlpha2D = -2.f;
    float ct3D = -999.f, ct3DErr = -1.f, ct2D = -999.f, ct2DErr = -1.f;
  };

  // photon conversion: AOD reco::Conversion (allConversions), MiniAOD pat::CompositeCandidate (oniaPhotonCandidates)
  struct SelectedConversion {
    int index = -1;                     // index in the conversion collection
    GlobalPoint vertex;                 // conversion vertex of the input collection
    float vertexProb = -1.f;            // its chi2 probability (AOD; -1 in MiniAOD, not stored)
    int flags = -1;                     // MiniAOD: userInt "flags" of oniaPhotonCandidates; -1 in AOD
    reco::Candidate::LorentzVector pairP4;   // pair momentum of the input collection
    reco::TransientTrack track1, track2; // positive, negative track
    std::optional<RefCountedKinematicParticle> photon;   // e+ e- vertex fit with colinearity constraint
    float fitProb = -1.f;               // chi2 probability of that fit (-1 if it failed)
    reco::Candidate::LorentzVector p4;  // from the fitted photon, else pairP4 (no energy-scale correction)
    // energy-scale correction (applyConversionScale; used by mu mu gamma(conv), not by chi_c): p -> p / s
    float energyScale = 1.f;            // s; 1 without a scale map
    reco::Candidate::LorentzVector p4Corr;   // p4 / s
    std::optional<RefCountedKinematicParticle> photonCorr;   // photon with the momentum / s
  };

  // chi_c -> J/psi gamma with a converted photon: energy-scale calibration of the conversions.
  // No kinematic fit: the masses use the dimuon momentum and the conversion momentum (SelectedConversion::p4).
  struct ChiCCandidate {
    int dimu = -1, conv = -1;           // indices into the dimuons and the conversions
    float mass = -1.f;                  // m(mu mu gamma)
    float q = -1.f;                     // m(mu mu gamma) - m(mu mu)
    float pt = -1.f, eta = -999.f;      // of the mu mu gamma system
    float phoDCA = -1.f;                // 3D distance of the photon line (conversion vertex, p) from the dimuon vertex [cm]
    float phoDCAxy = -1.f;              // the same in the transverse plane
    float phoFlight = -999.f;           // (conversion vertex - dimuon vertex) . p_hat [cm]; > 0 if the conversion is downstream
  };

  struct SelectedTrack {
    int index = -1;                     // index in the track collection
    const reco::Track* track = nullptr;
    reco::TransientTrack ttrack;
  };

  // charged track associated to a primary vertex (isolation, track compatibility);
  // AOD: tracks of the vertex fit, MiniAOD: packed candidates / lost tracks used in the PV fit
  struct PVTrack {
    reco::Track track;
    int pv = -1;                        // index in the primary vertex collection
  };

  // tracks of the candidate's PV (weight > 0.5 in its fit), without the tracks of the candidate
  struct PVTrackSums {
    int nTracks = 0;                    // number of tracks
    float sumPt = 0.f;                  // scalar sum of their pt
    float vecSumPt = 0.f;               // magnitude of the vector sum of their transverse momenta
    int mu1InPV = 0, mu2InPV = 0;       // the muon's inner track is one of the PV tracks
  };

  // isolation sums of one daughter of a candidate [GeV]
  struct IsoSums {
    float charged = -1.f, neutral = -1.f;
  };

  // B candidate: dimuon + other legs (photon / conversion / two photons / two kaon tracks)
  struct BCandidate {
    int dimuon = -1, mu1 = -1, mu2 = -1;
    std::vector<int> legs;              // indices of the other legs in their collections
    int pv = -1;                        // index in the primary vertex collection (lowest DCA)
    reco::Candidate::LorentzVector prefitP4;   // B from the reconstructed momenta
    reco::Candidate::LorentzVector xP4;        // the non-dimuon system (gamma, gamma gamma, K K)
    std::optional<MMGVertexFit::Result> fit;   // empty if the fit failed; daughters: mu1, mu2, legs...
    FlightInfo flight;                  // from the fitted vertex and momentum
    float massErr = -1.f;
    float helicity = -2.f, coplanarity = -1.f, cosThetaL = -2.f;
    float isolation = -1.f, maxTrackCompatibility = -1.f;
    PVTrackSums pvSums;
    std::vector<IsoSums> daughterIso;   // isolation without the B products: mu1, mu2, legs...
    // photon legs: Winter22 photon MVA without the contributions of mu1 and mu2 (PhotonMVANoMuons), per leg
    std::vector<float> legPhotonMvaNoMu;
    std::vector<int> legPhotonTightIdNoMu;
  };
  using MMGCandidate = BCandidate;

}  // namespace bmmg

#endif
