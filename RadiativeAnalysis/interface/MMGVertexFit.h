#ifndef BsToMuMuGammaAnalysis_RadiativeAnalysis_MMGVertexFit_h
#define BsToMuMuGammaAnalysis_RadiativeAnalysis_MMGVertexFit_h

#include "DataFormats/MuonReco/interface/Muon.h"
#include "DataFormats/EgammaCandidates/interface/Photon.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "DataFormats/GeometryVector/interface/GlobalPoint.h"
#include "RecoEcal/EgammaCoreTools/interface/EcalClusterLazyTools.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"
#include "RecoVertex/KinematicFitPrimitives/interface/RefCountedKinematicParticle.h"
#include "RecoVertex/KinematicFitPrimitives/interface/RefCountedKinematicVertex.h"
#include "RecoVertex/KinematicFitPrimitives/interface/RefCountedKinematicTree.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/Constants.h"
#include "TMatrixD.h"

#include <memory>
#include <optional>
#include <vector>

// Kinematic fit of B -> mu mu gamma with the photon measured by its ECAL cluster
// (needs the modified RecoVertex/KinematicFitPrimitives and RecoEcal/EgammaCoreTools).
//
// Typical use in an analyzer, one fit per candidate:
//   MMGVertexFit fitter(ebScale, eeScale);
//   reco::TransientTrack tt1 = ttBuilder->build(muon1.innerTrack()), tt2 = ...;   // must outlive the particles!
//   auto mu1 = MMGVertexFit::muonParticle(tt1);                  // once per muon and event
//   auto mu2 = MMGVertexFit::muonParticle(tt2);
//
// LIFETIME: KinematicParticleFactoryFromTransientTrack keeps a raw pointer to the TransientTrack it
// is given, so every TransientTrack passed to muonParticle / trackParticle / conversionParticle must
// stay alive (and must not be moved) as long as the particles and fit results are used. Photon
// tracks are owned by PhotonParticle / Result.
//   auto result = fitter.fitCandidate(*mu1, *mu2, photon, lazyTools, ttBuilder, pv);
//   if (result) { result->particle, result->vertex, result->daughters ... }
class MMGVertexFit
{
    public:
        // fitted B candidate (after the pointing constraint) and its decay vertex
        struct Result
        {
            // note: particle->lastConstraint() points to the constraint object local to fitCandidate()
            // and must not be used after the fit
            RefCountedKinematicParticle particle;               // B candidate after the pointing constraint
            RefCountedKinematicVertex vertex;                   // B decay vertex
            std::vector<RefCountedKinematicParticle> daughters; // fitted mu1, mu2, photon (in this order)

            // dimuon mass constraint (fitCandidate with a resonant dimuon: J/psi, psi(2S), phi): the muons are
            // first fitted to a common vertex with the PDG mass constraint (one global fit), and the resulting
            // dimuon particle enters the B fit in place of the two muons. The dimuon tree is attached below
            // the B, so daughters are still mu1, mu2, photons. vertexOnlyChi2/Ndof and the vertex chi2 do not
            // include the dimuon fit, whose chi2 (vertex + mass constraint) and ndof are given here.
            bool dimuonMassConstrained = false;
            double dimuonChi2 = -1., dimuonNdof = -1.;

            // angle [rad] between the fitted B momentum and SV - PV after the pointing constraint:
            // ~0 if the constraint is satisfied. The CMSSW parent fitter can return a tree that does not
            // satisfy it (e.g. after the iteration cap), up to anti-parallel (pi).
            double pointingAngle = -1.;
            // stage 1, common-vertex fit before the pointing constraint (unconstrained geometry)
            double vertexOnlyChi2 = -1., vertexOnlyNdof = -1.;
            GlobalPoint vertexOnlyPosition;
            GlobalVector vertexOnlyMomentum;

            // indices of the inputs in the vectors passed to fit(); -1 when fitCandidate() is called directly
            int mu1Index = -1;
            int mu2Index = -1;
            int photonIndex = -1;

            // The fitted photon particles keep raw pointers to the photon copies and their cluster
            // covariances; they are owned here so that they live as long as the result.
            std::vector<std::shared_ptr<const reco::Photon>> fitPhotons;
            std::vector<std::shared_ptr<const TMatrixD>> fitPhotonCovariances;
            std::vector<std::shared_ptr<const reco::TransientTrack>> fitPhotonTracks;
            // tracks the input particles point to, if the result owns them (set by fit(); empty when the
            // caller keeps the TransientTracks alive, as with fitCandidate())
            std::vector<std::shared_ptr<const reco::TransientTrack>> ownedTracks;
        };

        // scale factors for the photon measurement uncertainties (sigma, not variance):
        // cluster position along e_phi and e_theta, the two directions perpendicular to the photon,
        // and photon energy
        struct ErrorScale
        {
            double clusterPhi = 1.;
            double clusterTheta = 1.;
            double energy = 1.;
        };

        // ebScale, eeScale: scale factors for barrel and endcap photons
        MMGVertexFit(ErrorScale ebScale = {1., 1., 1.}, ErrorScale eeScale = {1., 1., 1.})
            : ebScale_(ebScale), eeScale_(eeScale) {}

        // cluster position covariance used in the fit: V' = S V S with
        // S = s_phi e_phi e_phi^T + s_theta e_theta e_theta^T + u u^T, u the photon direction
        TMatrixD clusterCovariance(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools) const;

        // false if the supercluster has no rechits, so its covariance cannot be computed;
        // happens in MiniAOD for photons that fail the reducedEgamma selection
        static bool hasClusterHits(const reco::Photon& photon);

        // photon energy uncertainty used in the fit
        double photonEnergyError(const reco::Photon& photon) const;

        // energy type used by the fit: the candidate P4 type, ecal_photons if it is undefined
        // (getCorrectedEnergy(Error) throws for an undefined type)
        static reco::Photon::P4type energyType(const reco::Photon& photon);

        // can the photon be used as a measurement in the fit? The fit needs a positive finite energy and
        // energy uncertainty, and a cluster covariance with two independent position measurements
        // (perpendicular to the photon). A one-crystal cluster has zero spread, for example.
        enum PhotonInputStatus { kPhotonOK = 0, kNoClusterHits = 1, kBadEnergy = 2, kBadEnergyError = 3,
                                 kBadCovariance = 4 };
        PhotonInputStatus photonInputStatus(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools) const;

        // kinematic particle of a muon (from its inner track); empty if the muon has no inner track.
        // Build it once per muon and event and reuse it for all candidates.
        static RefCountedKinematicParticle muonParticle(const reco::TransientTrack& muonTrack);

        // kinematic particle of a charged track with the given mass hypothesis (e.g. a kaon)
        static RefCountedKinematicParticle trackParticle(const reco::TransientTrack& track, double mass);

        // photon from a conversion: vertex fit of the e+ e- tracks with a colinearity constraint (no mass
        // constraint; the fitted mass is ~1 MeV); the photon at the conversion vertex as a standalone
        // particle, not attached to the fit tree (empty if the fit fails). momentumError: relative error
        // added in quadrature along the photon momentum (the track errors do not include bremsstrahlung).
        static std::optional<RefCountedKinematicParticle> conversionParticle(const reco::TransientTrack& e1,
            const reco::TransientTrack& e2, double momentumError = 0.);

        // copy of a standalone particle (e.g. of conversionParticle) with the momentum multiplied by factor
        // (energy-scale correction of a converted photon: factor = 1/s); the covariance is transformed
        // accordingly (relative momentum errors unchanged), position, mass, chi2 and ndof are kept
        static RefCountedKinematicParticle scaledParticle(const RefCountedKinematicParticle& particle, double factor);

        // dimuon from a resonance: vertex fit of the two muons with a mass constraint to the given mass;
        // returns the tree with the dimuon particle on top and the refitted muons (empty if the fit fails)
        static std::optional<RefCountedKinematicTree> massConstrainedDimuonTree(const RefCountedKinematicParticle& mu1,
            const RefCountedKinematicParticle& mu2, double mass);

        // PDG mass used in the dimuon mass constraint for a dimuon resonance flag (DimuonResonance):
        // J/psi, psi(2S) or phi; -1 for a non-resonant dimuon (not constrained)
        static double constraintMass(int resonance);

        // photon measured by its ECAL cluster; the photon copy and the covariance the particle points to
        // are returned together with it and must be kept alive (see Result::fitPhotons)
        struct PhotonParticle
        {
            RefCountedKinematicParticle particle;
            std::shared_ptr<const reco::Photon> photon;
            std::shared_ptr<const TMatrixD> covariance;
            std::shared_ptr<const reco::TransientTrack> track;   // the particle points to it
        };
        std::optional<PhotonParticle> photonParticle(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools,
            const TransientTrackBuilder* TTBuilder, const GlobalPoint& expansionPoint) const;

        // generic B fit: vertex fit of the particles, then the pointing constraint to pv.
        // Returns nothing if the fit fails or diverges (non-finite chi2 or mass).
        static std::optional<Result> fitParticles(const std::vector<RefCountedKinematicParticle>& particles,
            const GlobalPoint& pv);
        // alternative B fit: one common-vertex fit with the pointing constraint inside
        // (KinematicConstrainedVertexFitter + MultiTrackPointingKinematicConstraint), which refits the
        // daughters; the stage-1 vertex-only fit is still done for the vtxOnly quantities
        static std::optional<Result> fitParticlesPointing(const std::vector<RefCountedKinematicParticle>& particles,
            const GlobalPoint& pv);
        // Result from the final tree of a fit, with the stage-1 values; empty if the fit diverged
        static std::optional<Result> resultFromTree(RefCountedKinematicTree& tree, const GlobalPoint& pv,
            double vtxOnlyChi2, double vtxOnlyNdof, const GlobalPoint& vtxOnlyPosition, const GlobalVector& vtxOnlyMomentum);

        // angle [rad] between p and d (atan2 of |p x d| and p.d); -1 if one of them is null
        static double pointingAngle(const GlobalVector& p, const GlobalVector& d);

        // fit one mu mu gamma candidate; pv is the primary vertex used in the pointing constraint.
        // expansionPoint: start of the photon initial state (see photonParticle), pv if not given; it should be
        // the photon production vertex assumed for the photon momentum, so that the initial photon line passes
        // through the cluster.
        // resonance: dimuon resonance flag (DimuonResonance); for any value other than kNonResonant the dimuon is
        // mass-constrained to the PDG mass before the B fit (see Result::dimuonMassConstrained).
        // Returns nothing if the photon has no cluster hits or if the fit fails or diverges (also the
        // constrained dimuon fit: there is no fallback to the unconstrained fit).
        std::optional<Result> fitCandidate(const RefCountedKinematicParticle& mu1,
            const RefCountedKinematicParticle& mu2,
            const reco::Photon& photon,
            const EcalClusterLazyTools& lazyTools,
            const TransientTrackBuilder* TTBuilder,
            const GlobalPoint& pv,
            const std::optional<GlobalPoint>& expansionPoint = std::nullopt,
            int resonance = bmmg::kNonResonant) const;

        // the same with any number of photons (e.g. mu mu gamma gamma); daughters: mu1, mu2, photons...
        std::optional<Result> fitCandidate(const RefCountedKinematicParticle& mu1,
            const RefCountedKinematicParticle& mu2,
            const std::vector<const reco::Photon*>& photons,
            const EcalClusterLazyTools& lazyTools,
            const TransientTrackBuilder* TTBuilder,
            const GlobalPoint& pv,
            const std::optional<GlobalPoint>& expansionPoint = std::nullopt,
            int resonance = bmmg::kNonResonant) const;

        // one Result per mu mu gamma combination that was fitted successfully, all with the
        // pointing constraint to primaryVertices[0]; the Result indices refer to muons and photons.
        // Muons and photons are passed by pointer, so pat::Muon and pat::Photon (MiniAOD) work as well.
        std::vector<Result> fit(const std::vector<const reco::Muon*>& muons,
            const std::vector<const reco::Photon*>& photons,
            const EcalClusterLazyTools& lazyTools,
            const std::vector<reco::Vertex>& primaryVertices,
            const TransientTrackBuilder* TTBuilder) const;

    private:
        ErrorScale ebScale_;
        ErrorScale eeScale_;
};

#endif
