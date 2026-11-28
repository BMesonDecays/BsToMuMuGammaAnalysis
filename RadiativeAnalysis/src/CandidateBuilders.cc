#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/CandidateBuilders.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/CandidateObservables.h"

#include "DataFormats/Math/interface/deltaR.h"
#include "RecoVertex/KinematicFitPrimitives/interface/KinematicParticle.h"
#include "RecoVertex/KinematicFitPrimitives/interface/KinematicVertex.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace bmmg {

  namespace {
    TLorentzVector fittedP4(const RefCountedKinematicParticle& p) {
      const KinematicState& s = p->currentState();
      const GlobalVector m = s.globalMomentum();
      return TLorentzVector(m.x(), m.y(), m.z(), s.kinematicParameters().energy());
    }

    // a leg of a candidate for the isolation: direction, and the PF footprint for photons (nullptr otherwise)
    struct IsoLeg {
      reco::Candidate::LorentzVector p4;
      const std::vector<int>* footprint = nullptr;
    };

    // Common part of all channels: PV choice, fit (by the channel-specific "fit" function),
    // observables. Returns false if the candidate has no PV.
    class Finisher {
    public:
      Finisher(const std::vector<SelectedMuon>& muons, const std::vector<reco::Vertex>& pvs,
               const std::vector<PVTrack>& pvTracks,
               const std::vector<NeutralParticle>& neutrals,
               const TransientTrackBuilder& ttBuilder, const CandidateConfig& config)
          : muons_(muons), pvs_(pvs), pvTracks_(pvTracks), neutrals_(neutrals), ttBuilder_(ttBuilder), config_(config) {}

      // choose the PV for candidate c (prefitP4 must be set)
      bool choosePV(BCandidate& c, const DimuonCandidate& dimu) const {
        c.pv = lowestDCAVertex(pvs_, dimu.vtx, GlobalVector(c.prefitP4.px(), c.prefitP4.py(), c.prefitP4.pz()));
        return c.pv >= 0;
      }

      GlobalPoint pvPoint(const BCandidate& c) const {
        const reco::Vertex& pv = pvs_[c.pv];
        return GlobalPoint(pv.x(), pv.y(), pv.z());
      }

      // observables after the fit attempt; exclude: extra tracks of the candidate (conversion tracks, kaons);
      // legs: the legs in the order of c.legs, for their isolation (photons with their PF footprint)
      void observables(BCandidate& c, const std::vector<const reco::Track*>& exclude, const std::vector<IsoLeg>& legs) {
        const reco::Vertex& pv = pvs_[c.pv];
        const SelectedMuon& mu1 = muons_[c.mu1];
        const SelectedMuon& mu2 = muons_[c.mu2];
        TLorentzVector bP4, m1, m2, x;
        if (c.fit) {
          const KinematicState& s = c.fit->particle->currentState();
          const double massVar = s.kinematicParametersError().matrix()(6, 6);
          c.massErr = massVar > 0 ? std::sqrt(massVar) : -1.f;
          // the state of the top particle is at the decay vertex; its 7x7 covariance (x,y,z,px,py,pz,m)
          // gives the SV position, the momentum and their correlations
          const AlgebraicSymMatrix66 cov6 = s.kinematicParametersError().matrix().Sub<AlgebraicSymMatrix66>(0, 0);
          c.flight = flightInfo(pv, s.globalPosition(), s.globalMomentum(), cov6, config_.massHypothesis);
          bP4 = fittedP4(c.fit->particle);
          m1 = fittedP4(c.fit->daughters.at(0));
          m2 = fittedP4(c.fit->daughters.at(1));
          for (size_t k = 2; k < c.fit->daughters.size(); ++k) x += fittedP4(c.fit->daughters[k]);
        } else {
          bP4 = toTLV(c.prefitP4);
          m1 = toTLV(mu1.muon->p4());
          m2 = toTLV(mu2.muon->p4());
          x = toTLV(c.xP4);
        }
        c.helicity = helicityAngle(x, bP4);
        c.coplanarity = coplanarityAngle(m1, m2, x, bP4);
        c.cosThetaL = leptonAngle(m1, m2);   // m1 = mu+, m2 = mu-
        c.pvSums = pvTrackSums(pvTracks_, c.pv, mu1.track.track(), mu2.track.track(), exclude);
        daughterIsolations(c, mu1, mu2, exclude, legs);
        c.isolation = candidateIsolation(reco::Candidate::LorentzVector(bP4.Px(), bP4.Py(), bP4.Pz(), bP4.E()),
                                         *mu1.muon, *mu2.muon, pvTracks_, c.pv, exclude);
        if (config_.computeTrackCompatibility) {
          if (exclude.empty()) {   // depends only on the dimuon and the PV: cached
            const auto key = std::make_pair(c.dimuon, c.pv);
            auto it = compatibilityCache_.find(key);
            if (it == compatibilityCache_.end())
              it = compatibilityCache_
                       .emplace(key, maxTrackCompatibility(mu1.track, mu2.track, pvTracks_, c.pv, ttBuilder_))
                       .first;
            c.maxTrackCompatibility = it->second;
          } else {
            c.maxTrackCompatibility = maxTrackCompatibility(mu1.track, mu2.track, pvTracks_, c.pv, ttBuilder_, exclude);
          }
        }
      }

      // isolation of mu1, mu2 and the legs without the B products: all candidate tracks are removed from the charged
      // sums, the footprints of all photons of the candidate from the neutral sums
      void daughterIsolations(BCandidate& c, const SelectedMuon& mu1, const SelectedMuon& mu2,
                              const std::vector<const reco::Track*>& exclude, const std::vector<IsoLeg>& legs) const {
        std::vector<const reco::Track*> candTracks{&mu1.track.track(), &mu2.track.track()};
        candTracks.insert(candTracks.end(), exclude.begin(), exclude.end());
        std::vector<int> veto;
        for (const IsoLeg& l : legs)
          if (l.footprint) veto.insert(veto.end(), l.footprint->begin(), l.footprint->end());
        std::sort(veto.begin(), veto.end());
        auto iso = [&](const reco::Candidate::LorentzVector& p4, bool isPhoton) {
          // non-photon daughters: Muon POG inner veto cone of 0.01 for the neutrals
          return daughterIsolation(p4.eta(), p4.phi(), pvTracks_, c.pv, candTracks, neutrals_, veto,
                                   isPhoton ? 0. : 0.01, config_.isolationCone, config_.isolationMinChargedPt);
        };
        c.daughterIso.clear();
        c.daughterIso.push_back(iso(mu1.muon->p4(), false));
        c.daughterIso.push_back(iso(mu2.muon->p4(), false));
        for (const IsoLeg& l : legs) c.daughterIso.push_back(iso(l.p4, l.footprint != nullptr));
      }

      bool inWindow(const BCandidate& c) const {
        const double m = c.prefitP4.mass();
        return m >= config_.minPrefitMass && m <= config_.maxPrefitMass;
      }

    private:
      const std::vector<SelectedMuon>& muons_;
      const std::vector<reco::Vertex>& pvs_;
      const std::vector<PVTrack>& pvTracks_;
      const std::vector<NeutralParticle>& neutrals_;
      const TransientTrackBuilder& ttBuilder_;
      const CandidateConfig& config_;
      std::map<std::pair<int, int>, float> compatibilityCache_;   // (dimuon, pv) -> max track compatibility
    };

    // resonance flag passed to MMGVertexFit::fitCandidate: kNonResonant disables the dimuon mass constraint
    int fitResonance(const DimuonCandidate& dimu, const CandidateConfig& config) {
      return config.dimuonMassConstraint ? dimu.resonance : kNonResonant;
    }

    BCandidate startCandidate(int idimu, const DimuonCandidate& dimu) {
      BCandidate c;
      c.dimuon = idimu;
      c.mu1 = dimu.mu1;
      c.mu2 = dimu.mu2;
      return c;
    }

    bool muonParticles(const std::vector<SelectedMuon>& muons, const DimuonCandidate& d) {
      return muons[d.mu1].kinParticle && muons[d.mu2].kinParticle;
    }
  }  // namespace

  // ---------------------------------------------------------------------------- mu mu gamma
  std::vector<BCandidate> buildMuMuGamma(const std::vector<SelectedMuon>& muons,
                                         const std::vector<DimuonCandidate>& dimuons,
                                         const std::vector<SelectedPhoton>& photons,
                                         const std::vector<reco::Vertex>& pvs,
                                         const std::vector<PVTrack>& pvTracks,
                                         const std::vector<NeutralParticle>& neutrals,
                                         const EcalClusterLazyTools& lazyTools,
                                         const TransientTrackBuilder& ttBuilder,
                                         const MMGVertexFit& fitter,
                                         const CandidateConfig& config) {
    std::vector<BCandidate> candidates;
    Finisher finisher(muons, pvs, pvTracks, neutrals, ttBuilder, config);
    for (size_t id = 0; id < dimuons.size(); ++id) {
      const DimuonCandidate& dimu = dimuons[id];
      if (!dimu.vtxValid) continue;
      for (size_t ip = 0; ip < photons.size(); ++ip) {
        // photon produced at the dimuon vertex: reco::Photon::setVertex sets the direction to
        // caloPosition - dimu.vtx and keeps the energy. clone() keeps the full type (pat::Photon with
        // its embedded supercluster, needed by the fit); a reco::Photon copy would slice it.
        std::unique_ptr<reco::Photon> pho(photons[ip].photon->clone());
        pho->setVertex(reco::Photon::Point(dimu.vtx.x(), dimu.vtx.y(), dimu.vtx.z()));
        
        BCandidate c = startCandidate(id, dimu);
        c.legs = {static_cast<int>(ip)};
        c.xP4 = pho->p4();
        c.prefitP4 = dimu.p4 + c.xP4;
        if (!finisher.inWindow(c) || !finisher.choosePV(c, dimu)) continue;
        if (muonParticles(muons, dimu))
          // pointing constraint to the chosen PV; photon initial state at the dimuon vertex, consistent with pho
          c.fit = fitter.fitCandidate(*muons[dimu.mu1].kinParticle, *muons[dimu.mu2].kinParticle, *pho, lazyTools,
                                      &ttBuilder, finisher.pvPoint(c), dimu.vtx, fitResonance(dimu, config));
        finisher.observables(c, {}, {{pho->p4(), &photons[ip].footprint}});
        candidates.push_back(std::move(c));
      }
    }
    return candidates;
  }

  // ---------------------------------------------------------------------------- mu mu gamma(conversion)
  std::vector<BCandidate> buildMuMuConvGamma(const std::vector<SelectedMuon>& muons,
                                             const std::vector<DimuonCandidate>& dimuons,
                                             const std::vector<SelectedConversion>& conversions,
                                             const std::vector<reco::Vertex>& pvs,
                                             const std::vector<PVTrack>& pvTracks,
                                             const std::vector<NeutralParticle>& neutrals,
                                             const TransientTrackBuilder& ttBuilder,
                                             const CandidateConfig& config) {
    std::vector<BCandidate> candidates;
    Finisher finisher(muons, pvs, pvTracks, neutrals, ttBuilder, config);
    for (size_t id = 0; id < dimuons.size(); ++id) {
      const DimuonCandidate& dimu = dimuons[id];
      if (!dimu.vtxValid) continue;
      for (size_t ic = 0; ic < conversions.size(); ++ic) {
        const SelectedConversion& conv = conversions[ic];
        BCandidate c = startCandidate(id, dimu);
        c.legs = {static_cast<int>(ic)};
        c.xP4 = conv.p4Corr;   // energy-scale corrected (p4 if no scale map)
        c.prefitP4 = dimu.p4 + c.xP4;
        if (!finisher.inWindow(c) || !finisher.choosePV(c, dimu)) continue;
        if (muonParticles(muons, dimu) && conv.photonCorr)
          c.fit = (config.mmcgPointingInVertexFit ? MMGVertexFit::fitParticlesPointing : MMGVertexFit::fitParticles)(
              {*muons[dimu.mu1].kinParticle, *muons[dimu.mu2].kinParticle, *conv.photonCorr}, finisher.pvPoint(c));
        finisher.observables(c, {&conv.track1.track(), &conv.track2.track()}, {{conv.p4Corr, nullptr}});
        candidates.push_back(std::move(c));
      }
    }
    return candidates;
  }

  // ---------------------------------------------------------------------------- mu mu gamma gamma
  std::vector<BCandidate> buildMuMuGammaGamma(const std::vector<SelectedMuon>& muons,
                                              const std::vector<DimuonCandidate>& dimuons,
                                              const std::vector<SelectedPhoton>& photons,
                                              const std::vector<reco::Vertex>& pvs,
                                              const std::vector<PVTrack>& pvTracks,
                                              const std::vector<NeutralParticle>& neutrals,
                                              const EcalClusterLazyTools& lazyTools,
                                              const TransientTrackBuilder& ttBuilder,
                                              const MMGVertexFit& fitter,
                                              const CandidateConfig& config,
                                              const DiphotonConfig& diphoton) {
    std::vector<BCandidate> candidates;
    Finisher finisher(muons, pvs, pvTracks, neutrals, ttBuilder, config);
    for (size_t id = 0; id < dimuons.size(); ++id) {
      const DimuonCandidate& dimu = dimuons[id];
      if (!dimu.vtxValid) continue;
      const reco::Photon::Point dimuVtx(dimu.vtx.x(), dimu.vtx.y(), dimu.vtx.z());
      for (size_t i1 = 0; i1 < photons.size(); ++i1) {
        // photons produced at the dimuon vertex, as in buildMuMuGamma (clone() keeps the pat::Photon type)
        std::unique_ptr<reco::Photon> p1(photons[i1].photon->clone());
        p1->setVertex(dimuVtx);
        for (size_t i2 = i1 + 1; i2 < photons.size(); ++i2) {
          std::unique_ptr<reco::Photon> p2(photons[i2].photon->clone());
          p2->setVertex(dimuVtx);
          BCandidate c = startCandidate(id, dimu);
          c.legs = {static_cast<int>(i1), static_cast<int>(i2)};
          c.xP4 = p1->p4() + p2->p4();
          if (c.xP4.mass() < diphoton.minMass || c.xP4.mass() > diphoton.maxMass) continue;
          c.prefitP4 = dimu.p4 + c.xP4;
          if (!finisher.inWindow(c) || !finisher.choosePV(c, dimu)) continue;
          // pointing constraint to the chosen PV; photon initial states at the dimuon vertex, consistent with p1, p2
          if (muonParticles(muons, dimu))
            c.fit = fitter.fitCandidate(*muons[dimu.mu1].kinParticle, *muons[dimu.mu2].kinParticle,
                                        {p1.get(), p2.get()}, lazyTools, &ttBuilder, finisher.pvPoint(c), dimu.vtx,
                                        fitResonance(dimu, config));
          finisher.observables(c, {}, {{p1->p4(), &photons[i1].footprint}, {p2->p4(), &photons[i2].footprint}});
          candidates.push_back(std::move(c));
        }
      }
    }
    return candidates;
  }

  // ---------------------------------------------------------------------------- mu mu K K
  std::vector<BCandidate> buildMuMuKK(const std::vector<SelectedMuon>& muons,
                                      const std::vector<DimuonCandidate>& dimuons,
                                      const std::vector<SelectedTrack>& tracks,
                                      const std::vector<reco::Vertex>& pvs,
                                      const std::vector<PVTrack>& pvTracks,
                                      const std::vector<NeutralParticle>& neutrals,
                                      const TransientTrackBuilder& ttBuilder,
                                      const CandidateConfig& config,
                                      const KaonConfig& kaons,
                                      std::vector<SelectedTrack>& usedTracks) {
    std::vector<BCandidate> candidates;
    usedTracks.clear();
    std::map<int, int> usedIndex;   // index in "tracks" -> index in usedTracks
    auto useTrack = [&](int i) {
      auto it = usedIndex.find(i);
      if (it != usedIndex.end()) return it->second;
      usedTracks.push_back(tracks[i]);
      return usedIndex[i] = static_cast<int>(usedTracks.size()) - 1;
    };

    Finisher finisher(muons, pvs, pvTracks, neutrals, ttBuilder, config);
    const double mK = pdg::kaonMass;
    for (size_t id = 0; id < dimuons.size(); ++id) {
      const DimuonCandidate& dimu = dimuons[id];
      if (!dimu.vtxValid) continue;
      if (kaons.jpsiOnly && dimu.resonance != kJpsi) continue;
      const reco::Muon& mu1 = *muons[dimu.mu1].muon;
      const reco::Muon& mu2 = *muons[dimu.mu2].muon;

      // kaon candidates near this dimuon, excluding the muon tracks
      std::vector<int> near;
      for (size_t it = 0; it < tracks.size(); ++it) {
        const reco::Track& trk = *tracks[it].track;
        if (reco::deltaR(trk, dimu.p4) > kaons.maxDeltaR) continue;
        if (std::abs(trk.dz(math::XYZPoint(dimu.vtx.x(), dimu.vtx.y(), dimu.vtx.z()))) > kaons.maxDz) continue;
        if (reco::deltaR(trk, mu1) < 0.01 || reco::deltaR(trk, mu2) < 0.01) continue;
        near.push_back(it);
      }
      for (int iPlus : near) {
        const reco::Track& kPlus = *tracks[iPlus].track;
        if (kPlus.charge() <= 0) continue;
        for (int iMinus : near) {
          const reco::Track& kMinus = *tracks[iMinus].track;
          if (kMinus.charge() >= 0) continue;
          reco::Candidate::LorentzVector pk1, pk2;
          pk1.SetXYZT(kPlus.px(), kPlus.py(), kPlus.pz(), std::sqrt(kPlus.p() * kPlus.p() + mK * mK));
          pk2.SetXYZT(kMinus.px(), kMinus.py(), kMinus.pz(), std::sqrt(kMinus.p() * kMinus.p() + mK * mK));
          const reco::Candidate::LorentzVector kk = pk1 + pk2;
          if (kk.mass() < kaons.minKKMass || kk.mass() > kaons.maxKKMass) continue;

          BCandidate c = startCandidate(id, dimu);
          c.xP4 = kk;
          c.prefitP4 = dimu.p4 + kk;
          if (!finisher.inWindow(c) || !finisher.choosePV(c, dimu)) continue;
          c.legs = {useTrack(iPlus), useTrack(iMinus)};   // K+, K-
          if (muonParticles(muons, dimu))
            c.fit = MMGVertexFit::fitParticles({*muons[dimu.mu1].kinParticle, *muons[dimu.mu2].kinParticle,
                                                MMGVertexFit::trackParticle(tracks[iPlus].ttrack, mK),
                                                MMGVertexFit::trackParticle(tracks[iMinus].ttrack, mK)},
                                               finisher.pvPoint(c));
          finisher.observables(c, {&kPlus, &kMinus}, {{pk1, nullptr}, {pk2, nullptr}});
          candidates.push_back(std::move(c));
        }
      }
    }
    return candidates;
  }

  // ---------------------------------------------------------------------------- chi_c -> J/psi gamma(conv)
  std::vector<ChiCCandidate> buildChiC(const std::vector<DimuonCandidate>& dimuons,
                                       const std::vector<SelectedConversion>& conversions, const ChiCConfig& config) {
    std::vector<ChiCCandidate> candidates;
    for (size_t id = 0; id < dimuons.size(); ++id) {
      const DimuonCandidate& dimu = dimuons[id];
      if (!dimu.vtxValid || dimu.resonance != kJpsi) continue;
      for (size_t ic = 0; ic < conversions.size(); ++ic) {
        const SelectedConversion& conv = conversions[ic];
        const reco::Candidate::LorentzVector p4 = dimu.p4 + conv.p4;
        const double q = p4.mass() - dimu.p4.mass();
        if (q > config.maxQ) continue;
        ChiCCandidate c;
        c.dimu = id;
        c.conv = ic;
        c.mass = p4.mass();
        c.q = q;
        c.pt = p4.pt();
        c.eta = p4.eta();
        // photon line: through the conversion vertex along the photon momentum
        const GlobalVector pHat = GlobalVector(conv.p4.px(), conv.p4.py(), conv.p4.pz()).unit();
        const GlobalVector d = conv.vertex - dimu.vtx;
        c.phoFlight = d.dot(pHat);
        c.phoDCA = d.cross(pHat).mag();
        const GlobalVector dT(d.x(), d.y(), 0.), pT(pHat.x(), pHat.y(), 0.);
        c.phoDCAxy = pT.mag() > 0 ? std::abs(dT.x() * pT.y() - dT.y() * pT.x()) / pT.mag() : -1.f;
        candidates.push_back(c);
      }
    }
    return candidates;
  }

}  // namespace bmmg
