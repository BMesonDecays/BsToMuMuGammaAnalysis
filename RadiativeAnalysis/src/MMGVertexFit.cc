#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/MMGVertexFit.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/Constants.h"
#include "RecoVertex/KinematicFit/interface/KinematicConstrainedVertexFitter.h"
#include "RecoVertex/KinematicFit/interface/ColinearityKinematicConstraint.h"
#include "RecoVertex/KinematicFit/interface/MultiTrackPointingKinematicConstraint.h"

#include "RecoVertex/KinematicFitPrimitives/interface/KinematicParticle.h"
#include "RecoVertex/KinematicFitPrimitives/interface/KinematicParticleFactoryFromTransientTrack.h"
#include "RecoVertex/KinematicFitPrimitives/interface/VirtualKinematicParticleFactory.h"
#include "TrackingTools/TransientTrack/interface/TransientTrack.h"
#include "RecoVertex/KinematicFitPrimitives/interface/ParticleMass.h"
#include "TrackingTools/TrajectoryState/interface/FreeTrajectoryState.h"
#include "TrackingTools/TrajectoryParametrization/interface/CartesianTrajectoryError.h"
#include "RecoVertex/KinematicFit/interface/PointingKinematicConstraint.h"
#include "RecoVertex/KinematicFit/interface/KinematicParticleVertexFitter.h"
#include "RecoVertex/KinematicFit/interface/KinematicParticleFitter.h"
#include "RecoVertex/KinematicFitPrimitives/interface/KinematicTree.h"
#include "RecoVertex/VertexPrimitives/interface/VertexException.h"
#include "DataFormats/VertexReco/interface/Vertex.h"

#include <cmath>
#include <memory>

reco::Photon::P4type MMGVertexFit::energyType(const reco::Photon& photon)
    {
        // energy type used by ParticleKinematicLinearizedTrackState::computePhotonJacobians
        return photon.getCandidateP4type() == reco::Photon::undefined ? reco::Photon::ecal_photons
                                                                       : photon.getCandidateP4type();
    }

// covariancesXYZ gives the spatial spread of the shower, which overestimates the
// uncertainty of the cluster position; it is rescaled with factors from the cluster pulls.
// The scaling is done along e_phi and e_theta, the directions perpendicular to the photon
// that the fit measures, so the factors mean the same in the barrel and the endcap.
// The component along the photon (shower depth) drops out of the fit and is not scaled.
TMatrixD MMGVertexFit::scaledClusterCovariance(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools,
                                               bool& placeholder) const
    {
        const TMatrixD cov = lazyTools.covariancesXYZ(*photon.superCluster());
        const ErrorScale& scale = photon.isEB() ? ebScale_ : eeScale_;

        const double phi = photon.phi(), theta = photon.theta();
        const double ePhi[3] = {-std::sin(phi), std::cos(phi), 0.};
        const double eTheta[3] = {std::cos(theta) * std::cos(phi), std::cos(theta) * std::sin(phi), -std::sin(theta)};
        const double u[3] = {std::sin(theta) * std::cos(phi), std::sin(theta) * std::sin(phi), std::cos(theta)};

        TMatrixD S(3, 3);
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                S(a, b) = scale.clusterPhi * ePhi[a] * ePhi[b] + scale.clusterTheta * eTheta[a] * eTheta[b] + u[a] * u[b];
        // covariancesXYZ returns 999.9 in every element if no crystal has a positive weight: not a measurement
        placeholder = cov(0, 0) > 999. && cov(0, 1) > 999. && cov(1, 2) > 999.;
        return S * cov * S;
    }

TMatrixD MMGVertexFit::clusterCovariance(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools) const
    {
        bool placeholder = false;
        TMatrixD scaled = scaledClusterCovariance(photon, lazyTools, placeholder);
        const ErrorScale& scale = photon.isEB() ? ebScale_ : eeScale_;
        if (scale.clusterMinSigma > 0. && !placeholder)
            {
                const double phi = photon.phi(), theta = photon.theta();
                const double ePhi[3] = {-std::sin(phi), std::cos(phi), 0.};
                const double eTheta[3] = {std::cos(theta) * std::cos(phi), std::cos(theta) * std::sin(phi),
                                          -std::sin(theta)};
                applyMinimumSigma(scaled, ePhi, eTheta, scale.clusterMinSigma);
            }
        return scaled;
    }

namespace
    {
        // the 2x2 covariance in the plane (e1, e2): P_ij = e_i^T V e_j
        void projectCovariance(const TMatrixD& cov, const double* e1, const double* e2, double P[2][2])
            {
                const double* e[2] = {e1, e2};
                for (int i = 0; i < 2; ++i)
                    for (int j = 0; j < 2; ++j)
                        {
                            P[i][j] = 0.;
                            for (int a = 0; a < 3; ++a)
                                for (int b = 0; b < 3; ++b)
                                    P[i][j] += e[i][a] * cov(a, b) * e[j][b];
                        }
            }

        // two independent position measurements: both variances positive and the correlation not (numerically) 1
        bool isPositiveDefinite(const double P[2][2])
            {
                return P[0][0] > 0. && P[1][1] > 0. && P[0][0] * P[1][1] - P[0][1] * P[1][0] > 1e-6 * P[0][0] * P[1][1];
            }
    }

// One-crystal clusters (zero covariance) and clusters with all crystals in one row or column (rank 1, no spread
// across the row) have no usable position uncertainty in at least one direction, although their position is as
// good as that of larger clusters (report.md 2026-11-23, Study/ClusterCovStudy). For those, the eigenvalues of the
// 2x2 covariance in the plane perpendicular to the photon that are below minSigma^2 are raised to it; the
// covariance along the photon (which drops out of the fit) and regular clusters are not changed.
void MMGVertexFit::applyMinimumSigma(TMatrixD& cov, const double* ePhi, const double* eTheta, double minSigma)
    {
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                if (!std::isfinite(cov(a, b))) return;
        double P[2][2];
        projectCovariance(cov, ePhi, eTheta, P);
        if (isPositiveDefinite(P)) return;
        // eigen-decomposition of the symmetric 2x2 matrix
        const double tr = P[0][0] + P[1][1], diff = P[0][0] - P[1][1];
        const double root = std::sqrt(diff * diff + 4. * P[0][1] * P[0][1]);
        const double lambda[2] = {0.5 * (tr + root), 0.5 * (tr - root)};
        const double angle = 0.5 * std::atan2(2. * P[0][1], diff);   // eigenvector of lambda[0]
        const double v[2][2] = {{std::cos(angle), std::sin(angle)}, {-std::sin(angle), std::cos(angle)}};
        const double minVar = minSigma * minSigma;
        for (int k = 0; k < 2; ++k)
            {
                if (lambda[k] >= minVar) continue;
                // eigenvector in 3D, w = v_k0 e_phi + v_k1 e_theta; add (minVar - lambda_k) w w^T
                double w[3];
                for (int a = 0; a < 3; ++a) w[a] = v[k][0] * ePhi[a] + v[k][1] * eTheta[a];
                const double add = minVar - std::max(lambda[k], 0.);
                for (int a = 0; a < 3; ++a)
                    for (int b = 0; b < 3; ++b)
                        cov(a, b) += add * w[a] * w[b];
            }
    }

int MMGVertexFit::clusterCovarianceDegenerate(const reco::Photon& photon, const EcalClusterLazyTools& lazyTools) const
    {
        if (!hasClusterHits(photon)) return -1;
        bool placeholder = false;
        const TMatrixD scaled = scaledClusterCovariance(photon, lazyTools, placeholder);
        if (placeholder) return -1;
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                if (!std::isfinite(scaled(a, b))) return -1;
        const double phi = photon.phi(), theta = photon.theta();
        const double ePhi[3] = {-std::sin(phi), std::cos(phi), 0.};
        const double eTheta[3] = {std::cos(theta) * std::cos(phi), std::cos(theta) * std::sin(phi), -std::sin(theta)};
        double P[2][2];
        projectCovariance(scaled, ePhi, eTheta, P);
        return isPositiveDefinite(P) ? 0 : 1;
    }

bool MMGVertexFit::hasClusterHits(const reco::Photon& photon)
    {
        return !photon.superCluster()->hitsAndFractions().empty();
    }

MMGVertexFit::PhotonInputStatus MMGVertexFit::photonInputStatus(const reco::Photon& photon,
    const EcalClusterLazyTools& lazyTools) const
    {
        if (!hasClusterHits(photon)) return kNoClusterHits;
        const double energy = photon.getCorrectedEnergy(energyType(photon));
        if (!std::isfinite(energy) || energy <= 0.) return kBadEnergy;
        const double energyError = photonEnergyError(photon);
        if (!std::isfinite(energyError) || energyError <= 0.) return kBadEnergyError;

        // covariance projected on the two directions the fit measures (e_phi, e_theta)
        const TMatrixD cov = clusterCovariance(photon, lazyTools);
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                if (!std::isfinite(cov(a, b))) return kBadCovariance;
        const double phi = photon.phi(), theta = photon.theta();
        const double ePhi[3] = {-std::sin(phi), std::cos(phi), 0.};
        const double eTheta[3] = {std::cos(theta) * std::cos(phi), std::cos(theta) * std::sin(phi), -std::sin(theta)};
        double P[2][2];
        projectCovariance(cov, ePhi, eTheta, P);
        if (!isPositiveDefinite(P)) return kBadCovariance;
        return kPhotonOK;
    }

// The energy uncertainty of the photon candidate does not match the spread of E_reco - E_gen;
// it is rescaled with a factor from the photon energy pulls.
double MMGVertexFit::photonEnergyError(const reco::Photon& photon) const
    {
        const ErrorScale& scale = photon.isEB() ? ebScale_ : eeScale_;
        return scale.energy * photon.getCorrectedEnergyError(energyType(photon));
    }

RefCountedKinematicParticle MMGVertexFit::muonParticle(const reco::TransientTrack& muonTrack)
    {
        return trackParticle(muonTrack, bmmg::pdg::muonMass);
    }

RefCountedKinematicParticle MMGVertexFit::trackParticle(const reco::TransientTrack& track, double mass)
    {
        KinematicParticleFactoryFromTransientTrack pFactory;
        float chi = 0.f, ndf = 0.f, sigma = 1E-6;
        return pFactory.particle(track, ParticleMass(mass), chi, ndf, sigma);
    }

// The e+ e- tracks are fitted to a common vertex with a colinearity constraint (equal phi and theta
// at the vertex), as in the reco ConversionVertexFinder. No zero-mass constraint: the plain vertex fit
// often does not converge for the nearly parallel tracks, and a zero mass is unreachable for two
// colinear electrons (m >= 2 m_e), so constraining it moves the momentum by many sigma (report.md,
// 2026-11-17 and 2026-11-20). The photon keeps the fitted mass (~1 MeV).
// The photon is returned as a new particle without a tree. The top particle of the fit tree only
// keeps a raw pointer to its tree, and the B vertex fit treats a particle with a tree as a composite:
// FinalTreeBuilder modifies that tree and grafts it into the B tree. With one conversion photon reused
// for several B candidates this read a freed tree (crashes, ~1% of mmcg fits changed) or, with the
// tree kept alive, looped forever in KinematicTree::addTree.
std::optional<RefCountedKinematicParticle> MMGVertexFit::conversionParticle(const reco::TransientTrack& e1,
    const reco::TransientTrack& e2, double momentumError)
    {
        const std::vector<RefCountedKinematicParticle> electrons{trackParticle(e1, bmmg::pdg::electronMass),
                                                                 trackParticle(e2, bmmg::pdg::electronMass)};
        try
        {
            KinematicConstrainedVertexFitter fitter;
            ColinearityKinematicConstraint colinearity(ColinearityKinematicConstraint::PhiTheta);
            RefCountedKinematicTree tree = fitter.fit(electrons, &colinearity);
            if (!tree->isValid()) return std::nullopt;
            tree->movePointerToTheTop();
            const RefCountedKinematicParticle top = tree->currentParticle();
            float chi2 = top->chiSquared(), ndof = top->degreesOfFreedom();
            KinematicState state = top->currentState();
            if (momentumError > 0.)
            {
                // the electrons lose energy by bremsstrahlung, which the (pion-hypothesis) track fit does not
                // model: the momentum is biased low with a spread far above the track errors (report.md,
                // 2026-11-21). Add sigma(p)/p = momentumError along p, leaving the direction unchanged.
                AlgebraicSymMatrix77 cov = state.kinematicParametersError().matrix();
                const AlgebraicVector7& par = state.kinematicParameters().vector();
                const double s2 = momentumError * momentumError;
                for (int i = 3; i < 6; ++i)
                    for (int j = i; j < 6; ++j) cov(i, j) += s2 * par(i) * par(j);
                state = KinematicState(state.kinematicParameters(), KinematicParametersError(cov),
                                       state.particleCharge(), state.magneticField());
            }
            return VirtualKinematicParticleFactory().particle(state, chi2, ndof, RefCountedKinematicParticle());
        }
        catch (const VertexException&)
        {
            return std::nullopt;
        }
    }

RefCountedKinematicParticle MMGVertexFit::scaledParticle(const RefCountedKinematicParticle& particle, double factor)
    {
        const KinematicState& s = particle->currentState();
        AlgebraicVector7 par = s.kinematicParameters().vector();
        AlgebraicSymMatrix77 cov = s.kinematicParametersError().matrix();
        // J = diag(1, 1, 1, f, f, f, 1): cov' = J cov J
        auto f = [factor](int i) { return (i >= 3 && i < 6) ? factor : 1.; };
        for (int i = 0; i < 7; ++i)
        {
            if (i >= 3 && i < 6) par(i) *= factor;
            for (int j = i; j < 7; ++j) cov(i, j) *= f(i) * f(j);
        }
        const KinematicState scaled(KinematicParameters(par), KinematicParametersError(cov), s.particleCharge(),
                                    s.magneticField());
        float chi2 = particle->chiSquared(), ndof = particle->degreesOfFreedom();
        return VirtualKinematicParticleFactory().particle(scaled, chi2, ndof, RefCountedKinematicParticle());
    }

std::optional<MMGVertexFit::PhotonParticle> MMGVertexFit::photonParticle(const reco::Photon& photon,
    const EcalClusterLazyTools& lazyTools, const TransientTrackBuilder* TTBuilder, const GlobalPoint& expansionPoint) const
    {
        if (photonInputStatus(photon, lazyTools) != kPhotonOK) return std::nullopt;

        // copy of the photon with the rescaled energy uncertainty; the energy is unchanged.
        // clone() keeps the full type, e.g. pat::Photon with its embedded supercluster.
        std::shared_ptr<reco::Photon> fitPhoton(photon.clone());
        const reco::Photon::P4type p4type = energyType(*fitPhoton);
        fitPhoton->setCorrectedEnergy(p4type, fitPhoton->getCorrectedEnergy(p4type), photonEnergyError(photon), false);
        auto covariance = std::make_shared<TMatrixD>(clusterCovariance(*fitPhoton, lazyTools));

        // initial state: only used as the expansion point, the measurement is the cluster
        const GlobalVector p3(fitPhoton->px(), fitPhoton->py(), fitPhoton->pz());
        FreeTrajectoryState fts(expansionPoint, p3, TrackCharge(0), TTBuilder->field());
        AlgebraicSymMatrix66 cov{ROOT::Math::SMatrixIdentity()};
        fts.setCartesianError(CartesianTrajectoryError(cov));
        // owned by the result: the kinematic particle keeps a pointer to it
        auto phoTT = std::make_shared<const reco::TransientTrack>(TTBuilder->build(fts));

        KinematicParticleFactoryFromTransientTrack pFactory;
        float chi = 0.f, ndf = 0.f, sigma = 1E-6;
        PhotonParticle result;
        result.particle = pFactory.particle(*phoTT, ParticleMass(0.), chi, ndf, sigma, fitPhoton.get(), covariance.get());
        result.track = std::move(phoTT);
        result.photon = std::move(fitPhoton);
        result.covariance = std::move(covariance);
        return result;
    }

// Sequential fit of a B candidate:
//  1. Kalman vertex fit of the daughters (KinematicParticleVertexFitter). A photon enters through
//     its calorimeter cluster position and energy, so its momentum is pointed from the fitted
//     vertex to the cluster.
//  2. Pointing constraint on the top particle of the resulting tree (KinematicParticleFitter
//     with PointingKinematicConstraint): the B momentum must point from the primary vertex
//     to the B decay vertex. The constraint uses the full covariance of the B candidate,
//     including the correlations between the daughters from step 1.
// angle between two vectors, numerically stable also near 0 and pi; -1 if one of them is null
double MMGVertexFit::pointingAngle(const GlobalVector& p, const GlobalVector& d)
    {
        if (p.mag2() <= 0. || d.mag2() <= 0.) return -1.;
        return std::atan2(p.cross(d).mag(), p.dot(d));
    }

namespace
{
    struct Stage1 { double chi2 = -1., ndof = -1.; GlobalPoint position; GlobalVector momentum; };

    // stage 1: common-vertex fit of the particles; false if it fails (VertexException propagates)
    bool vertexOnlyFit(const std::vector<RefCountedKinematicParticle>& particles, RefCountedKinematicTree& tree,
                       Stage1& stage1)
        {
            KinematicParticleVertexFitter vertexFitter;
            tree = vertexFitter.fit(particles);
            if (!tree->isValid()) return false;
            tree->movePointerToTheTop();
            // copies: a later constraint fit replaces the top particle and its vertex
            const KinematicState s1 = tree->currentParticle()->currentState();
            const RefCountedKinematicVertex v1 = tree->currentDecayVertex();
            if (!v1->vertexIsValid()) return false;
            stage1.chi2 = v1->chiSquared();
            stage1.ndof = v1->degreesOfFreedom();
            stage1.position = v1->position();
            stage1.momentum = s1.globalMomentum();
            return true;
        }
}

// result from the final tree; the fitted daughters are read after the constraint fit: reading them
// before changed the result of the constraint fit (see report.md P1.2)
std::optional<MMGVertexFit::Result> MMGVertexFit::resultFromTree(RefCountedKinematicTree& tree, const GlobalPoint& pv,
    double vtxOnlyChi2, double vtxOnlyNdof, const GlobalPoint& vtxOnlyPosition, const GlobalVector& vtxOnlyMomentum)
    {
        Result result;
        result.daughters = tree->finalStateParticles();
        tree->movePointerToTheTop();
        result.particle = tree->currentParticle();
        result.vertex = tree->currentDecayVertex();
        if (!result.vertex->vertexIsValid()) return std::nullopt;

        // the constraint fit can diverge and still return a valid tree: such fits (non-finite chi2,
        // non-positive or absurd mass or momentum) are treated as failed
        const double fitMass = result.particle->currentState().mass();
        const double fitP = result.particle->currentState().globalMomentum().mag();
        if (!std::isfinite(result.vertex->chiSquared()) || !std::isfinite(fitMass) || fitMass <= 0. || fitMass > 100. ||
            !std::isfinite(fitP) || fitP > 1e4)
            return std::nullopt;
        result.vertexOnlyChi2 = vtxOnlyChi2;
        result.vertexOnlyNdof = vtxOnlyNdof;
        result.vertexOnlyPosition = vtxOnlyPosition;
        result.vertexOnlyMomentum = vtxOnlyMomentum;
        result.pointingAngle = pointingAngle(result.particle->currentState().globalMomentum(),
                                             result.vertex->position() - pv);
        return result;
    }

std::optional<MMGVertexFit::Result> MMGVertexFit::fitParticles(const std::vector<RefCountedKinematicParticle>& particles,
    const GlobalPoint& pv)
    {
        KinematicParticleFitter constraintFitter;
        PointingKinematicConstraint pointingConstraint(pv);
        RefCountedKinematicTree tree;
        Stage1 stage1;
        try
        {
            if (!vertexOnlyFit(particles, tree, stage1)) return std::nullopt;
            tree = constraintFitter.fit(&pointingConstraint, tree);
            if (!tree->isValid()) return std::nullopt;
        }
        catch (const VertexException&)
        {
            return std::nullopt;
        }
        return resultFromTree(tree, pv, stage1.chi2, stage1.ndof, stage1.position, stage1.momentum);
    }

// Alternative: the pointing constraint inside the common-vertex fit (KinematicConstrainedVertexFitter
// with MultiTrackPointingKinematicConstraint), so the daughters and the vertex are refitted with it.
// The stage-1 fit is still done for the vtxOnly quantities.
std::optional<MMGVertexFit::Result> MMGVertexFit::fitParticlesPointing(
    const std::vector<RefCountedKinematicParticle>& particles, const GlobalPoint& pv)
    {
        RefCountedKinematicTree tree;
        Stage1 stage1;
        try
        {
            if (!vertexOnlyFit(particles, tree, stage1)) return std::nullopt;
            GlobalPoint ref = pv;
            MultiTrackPointingKinematicConstraint pointing(ref);
            KinematicConstrainedVertexFitter fitter;
            tree = fitter.fit(particles, &pointing);
            if (!tree->isValid()) return std::nullopt;
        }
        catch (const VertexException&)
        {
            return std::nullopt;
        }
        return resultFromTree(tree, pv, stage1.chi2, stage1.ndof, stage1.position, stage1.momentum);
    }

std::optional<MMGVertexFit::Result> MMGVertexFit::fitCandidate(const RefCountedKinematicParticle& mu1,
    const RefCountedKinematicParticle& mu2,
    const reco::Photon& photon,
    const EcalClusterLazyTools& lazyTools,
    const TransientTrackBuilder* TTBuilder,
    const GlobalPoint& pv) const
    {
        return fitCandidate(mu1, mu2, std::vector<const reco::Photon*>{&photon}, lazyTools, TTBuilder, pv);
    }

std::optional<MMGVertexFit::Result> MMGVertexFit::fitCandidate(const RefCountedKinematicParticle& mu1,
    const RefCountedKinematicParticle& mu2,
    const std::vector<const reco::Photon*>& photons,
    const EcalClusterLazyTools& lazyTools,
    const TransientTrackBuilder* TTBuilder,
    const GlobalPoint& pv) const
    {
        std::vector<RefCountedKinematicParticle> particles{mu1, mu2};
        std::vector<PhotonParticle> photonParticles;
        for (const reco::Photon* pho : photons)
        {
            auto pp = photonParticle(*pho, lazyTools, TTBuilder, pv);
            if (!pp) return std::nullopt;
            particles.push_back(pp->particle);
            photonParticles.push_back(std::move(*pp));
        }
        auto result = fitParticles(particles, pv);
        if (!result) return std::nullopt;
        for (auto& pp : photonParticles)
        {
            result->fitPhotons.push_back(std::move(pp.photon));
            result->fitPhotonCovariances.push_back(std::move(pp.covariance));
            result->fitPhotonTracks.push_back(std::move(pp.track));
        }
        return result;
    }

std::vector<MMGVertexFit::Result> MMGVertexFit::fit(const std::vector<const reco::Muon*>& muons,
    const std::vector<const reco::Photon*>& photons,
    const EcalClusterLazyTools& lazyTools,
    const std::vector<reco::Vertex>& primaryVertices,
    const TransientTrackBuilder* TTBuilder) const
    {
        std::vector<Result> results;
        if (primaryVertices.empty()) return results;

        const GlobalPoint pv(primaryVertices[0].position().x(), primaryVertices[0].position().y(), primaryVertices[0].position().z());

        // kinematic particles of the muons, built once. The particles keep raw pointers to their
        // TransientTracks, so the tracks are shared with every result that uses them.
        std::vector<std::shared_ptr<const reco::TransientTrack>> muonTracks(muons.size());
        std::vector<std::optional<RefCountedKinematicParticle>> muonKinematicParticles;
        for (size_t i = 0; i < muons.size(); ++i)
        {
            const reco::Muon* recoMu = muons[i];
            if (recoMu->track().isNull()) { muonKinematicParticles.push_back(std::nullopt); continue; }
            muonTracks[i] = std::make_shared<const reco::TransientTrack>(TTBuilder->build(recoMu->track()));
            muonKinematicParticles.push_back(muonParticle(*muonTracks[i]));
        }

        for (unsigned int i = 0; i < muons.size(); i++)
        {
            if (!muonKinematicParticles[i]) continue;
            for (unsigned int j = i+1; j < muons.size(); j++)
            {
                if (!muonKinematicParticles[j]) continue;
                for (unsigned int k = 0; k < photons.size(); k++)
                {
                    auto result = fitCandidate(*muonKinematicParticles[i], *muonKinematicParticles[j], *photons[k], lazyTools, TTBuilder, pv);
                    if (!result) continue;
                    result->mu1Index = i;
                    result->mu2Index = j;
                    result->photonIndex = k;
                    result->ownedTracks = {muonTracks[i], muonTracks[j]};
                    results.push_back(std::move(*result));
                }
            }
        }
        return results;
    }
