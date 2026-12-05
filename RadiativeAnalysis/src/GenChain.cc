#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/GenChain.h"
#include <cmath>
#include <algorithm>
#include <iostream>
#include <limits>

using namespace std;


namespace {
  // hadron with exactly one charm quark (D, D*, Lambda_c, ...); charmonium is not included
  bool isOpenCharm(int pdgId) {
    const int a = std::abs(pdgId);
    const int q1 = (a / 1000) % 10, q2 = (a / 100) % 10, q3 = (a / 10) % 10;
    if (q2 == 0) return false;               // not a hadron
    const int nCharm = (q1 == 4) + (q2 == 4) + (q3 == 4);
    return nCharm == 1;
  }
}

GenDecayChain::GenDecayChain(const std::vector<reco::GenParticle>& genParticles_in,
                             const std::vector<pat::PackedGenParticle>* packed) :
    genParticles_(genParticles_in),
    BMeson_(nullptr),
    muPlus_(nullptr),
    muMinus_(nullptr),
    jpsi_(nullptr),
    neutralMeson_(nullptr),
    vectorMeson_(nullptr)
{
    if (packed) {
        for (const auto& q : *packed) {
            finalState_.push_back(&q);
            // a packed particle that is also kept in the pruned collection points to its pruned copy
            const auto& pruned = q.lastPrunedRef();
            const bool inPruned = pruned.isNonnull() && pruned.isAvailable() && pruned->status() == 1;
            if (!inPruned && q.numberOfMothers() > 0 && q.mother(0))
                packedChildren_.emplace(q.mother(0), &q);
        }
    } else {
        for (const auto& p : genParticles_)
            if (p.status() == 1) finalState_.push_back(&p);
    }
    analyze();
}
void GenDecayChain::analyze() {
    findBMeson();
   
    if (!BMeson_) {
        info_.isValid = false;
        return;
    }
    walkDecayChain();
    extractKinematics();
    computeLifetimeVariables();
    classifyDecayMode();
    selectSignalParticles();
    sortPhotonsByPt();         // before the angular variables, which use the leading photon(s)
    computeAngularVariables();
    fillDileptonVariables();
    info_.isValid = true;
    info_.isHardProcess = isFromHardProcess(BMeson_);
}


void GenDecayChain::findBMeson() {
    // Priority: Look for Bs (531), Bd (511), then pi0 (111)
    // Take the first hard-process B meson found
   
    for (const auto& p : genParticles_) {
        int absId = abs(p.pdgId());
        if (absId == 531 || absId == 511) {
            // look for muons in the decay chain
            int nMuons = countMuonsInDecayChain(&p);

            if (nMuons == 2) {
                // now find the oldest ancestor B meson in the chain (handle oscillations)
                const reco::Candidate* current = &p;
                while (current->mother() && abs(current->mother()->pdgId()) == absId)
                    current = current->mother();
                BMeson_ = current;
                info_.motherPdgId = current->pdgId();
                return;
            }
        }
    }
    // pi0 gun samples: no b hadron in the event, take the first pi0.
    // In events with b hadrons (e.g. a B without two muons) no fallback is done.
    for (const auto& p : genParticles_) {
        const int absId = abs(p.pdgId());
        if ((absId / 100) % 10 == 5 || (absId / 1000) % 10 == 5) return;   // b meson or b baryon
    }
    for (const auto& p : genParticles_) {
        int absId = abs(p.pdgId());
        if (absId == 111) {
            BMeson_ = &p;
            info_.motherPdgId = p.pdgId();
            return;
        }
    }
}


void GenDecayChain::walkDecayChain() {
    if (!BMeson_) return;
    processDaughters(BMeson_);
    identifyResonances();
}

// Process daughters of a given particle
std::vector<const reco::Candidate*> GenDecayChain::daughters(const reco::Candidate* mother) const {
    std::vector<const reco::Candidate*> d;
    if (!mother) return d;
    for (size_t i = 0; i < mother->numberOfDaughters(); ++i)
        if (mother->daughter(i)) d.push_back(mother->daughter(i));
    auto range = packedChildren_.equal_range(mother);
    for (auto it = range.first; it != range.second; ++it) d.push_back(it->second);
    return d;
}

void GenDecayChain::processDaughters(const reco::Candidate* mother) {
    if (!mother) return;
   
    for (const reco::Candidate* dau : daughters(mother)) {
       
        int dauId = dau->pdgId();
        int absDauId = abs(dauId);
       
        // Muons
        if (absDauId == 13) {
            if (dauId == -13 && !muPlus_) {  // mu+
                muPlus_ = dau;
            } else if (dauId == 13 && !muMinus_) {  // mu-
                muMinus_ = dau;
            }
        }
        // Photons
        else if (absDauId == 22) {
            photons_.push_back(dau);
        }
        // J/psi
        else if (absDauId == 443) {
            jpsi_ = dau;
            processCascade(dau);  // Process J/psi daughters
        }
        // K*0, K*+, K*-
        else if (absDauId == 313 || absDauId == 323) {
            vectorMeson_ = dau;
            processCascade(dau);
        }
        // phi
        else if (absDauId == 333) {
            vectorMeson_ = dau;
            processCascade(dau);
        }
        // Neutral mesons: pi0, eta, etap
        else if (absDauId == 111 || absDauId == 221 || absDauId == 331) {
            neutralMeson_ = dau;
            processCascade(dau);
        }
        // If daughter is another B meson (rare oscillation), skip
        else if (absDauId == 531 || absDauId == 511) {
            // Recursive call for oscillated B
            processDaughters(dau);
        }
        // Other intermediate states
        else {
            // Recursively process cascade decays
            processCascade(dau);
        }
    }
}


void GenDecayChain::processCascade(const reco::Candidate* intermediate) {
    if (!intermediate) return;
   
    for (const reco::Candidate* dau : daughters(intermediate)) {
       
        int dauId = dau->pdgId();
        int absDauId = abs(dauId);
       
        // Collect muons from resonance decays
        if (absDauId == 13) {
            if (dauId == -13 && !muPlus_) {
                muPlus_ = dau;
            } else if (dauId == 13 && !muMinus_) {
                muMinus_ = dau;
            }
        }
        // Collect photons from neutral meson decays
        else if (absDauId == 22) {
            photons_.push_back(dau);
        }
        // Further cascades (rare, but handle them)
        else {
            processCascade(dau);
        }
    }
}


void GenDecayChain::identifyResonances() {
    if (jpsi_) {
        info_.jpsiPdgId = jpsi_->pdgId();
        info_.jpsiP4.SetPxPyPzE(jpsi_->px(), jpsi_->py(), jpsi_->pz(), jpsi_->energy());
        info_.hasJpsi = true;
    }
   
    if (neutralMeson_) {
        info_.neutralMesonId = neutralMeson_->pdgId();
        info_.neutralMesonP4.SetPxPyPzE(neutralMeson_->px(), neutralMeson_->py(),
                                       neutralMeson_->pz(), neutralMeson_->energy());
        info_.hasNeutralMeson = true;
    }
   
    if (vectorMeson_) {
        info_.vectorMesonId = vectorMeson_->pdgId();
        info_.vectorMesonP4.SetPxPyPzE(vectorMeson_->px(), vectorMeson_->py(),
                                      vectorMeson_->pz(), vectorMeson_->energy());
        info_.hasVectorMeson = true;
    }
}


void GenDecayChain::extractKinematics() {
    // B meson
    if (BMeson_) {
        info_.Bp4.SetPxPyPzE(BMeson_->px(), BMeson_->py(), BMeson_->pz(), BMeson_->energy());
    }
   
    // Muons
    if (muPlus_) {
        info_.hasMuonPlus = true;
        info_.muPlusP4.SetPxPyPzE(muPlus_->px(), muPlus_->py(), muPlus_->pz(), muPlus_->energy());
        const reco::Candidate* muPlusMom = findMother(muPlus_);
        info_.muPlusMotherId = muPlusMom ? muPlusMom->pdgId() : 0;
        info_.nMuons++;
    }
   
    if (muMinus_) {
        info_.hasMuonMinus = true;
        info_.muMinusP4.SetPxPyPzE(muMinus_->px(), muMinus_->py(), muMinus_->pz(), muMinus_->energy());
        const reco::Candidate* muMinusMom = findMother(muMinus_);
        info_.muMinusMotherId = muMinusMom ? muMinusMom->pdgId() : 0;
        info_.nMuons++;
    }
   
    // Photons
    info_.nPhotons = photons_.size();
    for (auto* photon : photons_) {
        PhotonInfo pInfo;
        pInfo.p4.SetPxPyPzE(photon->px(), photon->py(), photon->pz(), photon->energy());
        pInfo.origin = classifyPhotonOrigin(photon);
       
        const reco::Candidate* mother = findMother(photon);
        pInfo.motherPdgId = mother ? mother->pdgId() : 0;
        pInfo.isHardProcess = isFromHardProcess(photon);
        pInfo.particle = photon;

        // Compute deltaR to muons
        if (muPlus_) {
            pInfo.deltaR_mu1 = deltaR(photon->eta(), photon->phi(),
                                     muPlus_->eta(), muPlus_->phi());
        }
        if (muMinus_) {
            pInfo.deltaR_mu2 = deltaR(photon->eta(), photon->phi(),
                                     muMinus_->eta(), muMinus_->phi());
        }
       
        info_.photons.push_back(pInfo);
    }
}

//This is wrong : I have to it with proper fitting of vertex
void GenDecayChain::computeLifetimeVariables() {
    if (!BMeson_) return;
    extractVertexInfo();
    float dx = info_.Bdecayvtx.X() - info_.Bvtx.X();
    float dy = info_.Bdecayvtx.Y() - info_.Bvtx.Y();
    float dz = info_.Bdecayvtx.Z() - info_.Bvtx.Z();
    info_.BLxy = sqrt(dx*dx + dy*dy);
    float BL = sqrt(dx*dx + dy*dy + dz*dz);
    float mB = info_.Bp4.M();
    float ptB = info_.Bp4.Pt();
   
    if (ptB > 0 && mB > 0) {
        info_.Bct2D = info_.BLxy * mB / ptB;
        info_.Bct3D = BL * mB / info_.Bp4.P();
    }
}


void GenDecayChain::extractVertexInfo() {
    if (!BMeson_) return;
    info_.Bvtx.SetXYZ(BMeson_->vx(), BMeson_->vy(), BMeson_->vz());
    if (BMeson_->numberOfDaughters() > 0) {
        const reco::Candidate* firstDau = BMeson_->daughter(0);
        // find the first daughter after oscillations
        while (firstDau && abs(firstDau->pdgId()) == abs(info_.motherPdgId) &&
               firstDau->numberOfDaughters() > 0) {
            firstDau = firstDau->daughter(0);
        }
        if (firstDau) {
            info_.Bdecayvtx.SetXYZ(firstDau->vx(), firstDau->vy(), firstDau->vz());
        }
    } else {
        info_.Bdecayvtx = info_.Bvtx;
    }
}

void GenDecayChain::classifyDecayMode() {
    int absBId = abs(info_.motherPdgId);
    int nMu = info_.nMuons;
    // photons counted by their origin (PhotonInfo::origin): a topology needs photons from the expected source.
    // Others are not counted, e.g. PHOTOS FSR (attached to the J/psi: pFromResonance; to a muon: pFSR).
    // Note: PHOTOS FSR attached to the B itself (e.g. Bs -> mu mu + FSR) is pFromB and still counts.
    int nGamFromB = 0, nGamFromNeutral = 0;
    for (const PhotonInfo& p : info_.photons) {
        if (p.origin == PhotonOrigin::pFromB) ++nGamFromB;
        else if (p.origin == PhotonOrigin::pFromNeutral) ++nGamFromNeutral;
    }

   
    // Pi0 gun sample

    if (absBId == 111) {
        info_.decayMode = kPi0_Gun;
        info_.is3BodyDecay = false;
        info_.is4BodyDecay = false;
        return;
    }
   
    
    // Three-body decays: B → μμγ
   
    // >= 1 / >= 2 photons of the expected origin: further photons (FSR) are allowed
    if (nMu == 2 && nGamFromB >= 1 && !info_.hasJpsi && !info_.hasNeutralMeson) {
        info_.is3BodyDecay = true;
       
        if (absBId == 531) {
            // Check for vector meson intermediate states
            if (info_.hasVectorMeson) {
                int vecId = abs(info_.vectorMesonId);
                if (vecId == 313) info_.decayMode = kBs_Kstar0_Gamma;
                else if (vecId == 333) info_.decayMode = kBs_Phi_Gamma;
                else info_.decayMode = kBs_MuMu_Gamma;  // Default
            } else {
                info_.decayMode = kBs_MuMu_Gamma;  // Direct Bs → μμγ
            }
        } else if (absBId == 511) {
            if (info_.hasVectorMeson) {
                info_.decayMode = kBd_Kstar_Gamma;
            } else {
                info_.decayMode = kBd_MuMu_Gamma;  // Direct Bd → μμγ
            }
        } else {
            info_.decayMode = kUnknown;
        }
        return;
    }
   
    
    // J/psi radiative: B → J/ψ(→μμ) + γ
 
    if (nMu == 2 && nGamFromB >= 1 && info_.hasJpsi && !info_.hasNeutralMeson) {
        info_.is3BodyDecay = true;
       
        if (absBId == 531) {
            info_.decayMode = kBs_Jpsi_Gamma;
        } else if (absBId == 511) {
            info_.decayMode = kBd_Jpsi_Gamma;
        } else {
            info_.decayMode = kUnknown;
        }
        return;
    }
   
    // ========================================================================
    // Four-body decays: B → J/ψ(→μμ) + X(→γγ)
    // ========================================================================
    if (nMu == 2 && nGamFromNeutral >= 2 && info_.hasJpsi && info_.hasNeutralMeson) {
        info_.is4BodyDecay = true;
       
        const int neutralId = abs(info_.neutralMesonId);
        const bool isBs = (absBId == 531), isBd = (absBId == 511);
        if (neutralId == 111) {
            info_.decayMode = isBs ? kBs_Jpsi_Pi0 : (isBd ? kBd_Jpsi_Pi0 : kUnknown);
        } else if (neutralId == 221) {
            info_.decayMode = isBs ? kBs_Jpsi_Eta : (isBd ? kBd_Jpsi_Eta : kUnknown);
        } else if (neutralId == 331) {
            info_.decayMode = isBs ? kBs_Jpsi_Etap : (isBd ? kBd_Jpsi_Etap : kUnknown);
        } else {
            info_.decayMode = kUnknown;
        }
        return;
    }
    info_.decayMode = kUnknown;
}


void GenDecayChain::selectSignalParticles() {
    signalMuons_.clear();
    signalPhotons_.clear();
    if (muPlus_) signalMuons_.push_back(muPlus_);
    if (muMinus_) signalMuons_.push_back(muMinus_);

    int wanted = PhotonOrigin::pUnknown;   // pUnknown: no photon is matched
    if (info_.is3BodyDecay) wanted = PhotonOrigin::pFromB;
    else if (info_.is4BodyDecay || info_.decayMode == kPi0_Gun) wanted = PhotonOrigin::pFromNeutral;
    if (wanted == PhotonOrigin::pUnknown) return;
    for (const reco::Candidate* pho : photons_)
        if (classifyPhotonOrigin(pho) == wanted) signalPhotons_.push_back(pho);
}

bool GenDecayChain::belongsTo(const reco::Candidate* finalState,
                              const std::vector<const reco::Candidate*>& particles) const {
    if (!finalState) return false;
    // MiniAOD: a packed particle kept in the pruned collection is compared through its pruned copy
    // (the chain is walked on the pruned collection); other packed particles are themselves in the chain
    const reco::Candidate* start = finalState;
    if (auto q = dynamic_cast<const pat::PackedGenParticle*>(finalState)) {
        const auto& pruned = q->lastPrunedRef();
        if (pruned.isNonnull() && pruned.isAvailable() && pruned->status() == 1) start = pruned.get();
    }
    for (const reco::Candidate* p : particles)
        if (finalState == p || isAncestor(p, start)) return true;   // isAncestor includes start == p
    return false;
}

void GenDecayChain::computeAngularVariables() {
   
    if (info_.is3BodyDecay && info_.nPhotons >= 1) {
        TLorentzVector photon = info_.photons[0].p4;
        info_.helicity3 = computeHelicity(photon, info_.Bp4);
       
        if (info_.hasMuonPlus && info_.hasMuonMinus) {
            info_.coplanarity3 = computeCoplanarity(info_.muPlusP4, info_.muMinusP4,
                                                   photon, info_.Bp4);
            info_.cosTheta_l = computeLeptonAngle(info_.muPlusP4, info_.muMinusP4, info_.Bp4);
            info_.triBodyMass = (info_.muPlusP4 + info_.muMinusP4 + photon).M();
        }
    }
   

    // photons of the neutral meson (pi0 / eta / eta'): other photons (e.g. PHOTOS FSR from the J/psi) are not used.
    // The diphoton variables need exactly two of them (X -> gamma gamma); otherwise (e.g. eta -> 3 pi0)
    // they keep their default (-999).
    std::vector<const PhotonInfo*> fromNeutral;
    for (const PhotonInfo& p : info_.photons)
        if (p.origin == PhotonOrigin::pFromNeutral) fromNeutral.push_back(&p);
    if (fromNeutral.size() != 2) return;
    const TLorentzVector& photon1 = fromNeutral[0]->p4;   // pt-ordered (sortPhotonsByPt)
    const TLorentzVector& photon2 = fromNeutral[1]->p4;

    // opening of the two photons (4-body modes, pi0 gun)
    info_.diphotonDeltaR = photon1.DeltaR(photon2);

    if (info_.is4BodyDecay) {
        TLorentzVector diphoton = photon1 + photon2;

        info_.helicity4 = computeHelicity(diphoton, info_.Bp4);

        if (info_.hasMuonPlus && info_.hasMuonMinus) {
            info_.coplanarity4 = computeCoplanarity(info_.muPlusP4, info_.muMinusP4,
                                                   diphoton, info_.Bp4);
            info_.fourBodyMass = (info_.muPlusP4 + info_.muMinusP4 + diphoton).M();
        }

        info_.diphotonMass = diphoton.M();
        info_.diphotonPt = diphoton.Pt();
    }
}


void GenDecayChain::fillDileptonVariables() {
    if (info_.hasMuonPlus && info_.hasMuonMinus) {
        TLorentzVector dimuon = info_.muPlusP4 + info_.muMinusP4;
        info_.dimuonMass = dimuon.M();
        info_.dimuonPt = dimuon.Pt();
    }
}


float GenDecayChain::computeHelicity(const TLorentzVector& daughter,
                                    const TLorentzVector& parent) const {
    // Boost daughter to parent rest frame
    TLorentzVector dau_boosted = daughter;
    TVector3 boost = -parent.BoostVector();
    dau_boosted.Boost(boost);
   
    // Helicity = cos(theta) in parent rest frame
    TVector3 parentDir = parent.Vect().Unit();
    TVector3 dauDir = dau_boosted.Vect().Unit();
   
    return parentDir.Dot(dauDir);
}


float GenDecayChain::computeCoplanarity(const TLorentzVector& p1, const TLorentzVector& p2,
                                       const TLorentzVector& p3, const TLorentzVector& p4) const {
    // Plane 1: defined by p1 and p2
    TVector3 normal1 = p1.Vect().Cross(p2.Vect());
   
    // Plane 2: defined by p3 and p4
    TVector3 normal2 = p3.Vect().Cross(p4.Vect());
   
    // Angle between planes
    if (normal1.Mag() < 1e-10 || normal2.Mag() < 1e-10) return -999;
   
    float cosPhi = normal1.Dot(normal2) / (normal1.Mag() * normal2.Mag());
    cosPhi = std::max(-1.0f, std::min(1.0f, cosPhi));  // Clamp to [-1,1]
   
    return acos(cosPhi);
}

// lepton angle in dilepton rest frame

float GenDecayChain::computeLeptonAngle(const TLorentzVector& lPlus,
                                       const TLorentzVector& lMinus,
                                       const TLorentzVector& parent) const {
    TLorentzVector dilepton = lPlus + lMinus;
   
    // Boost l+ to dilepton rest frame
    TLorentzVector lPlus_boosted = lPlus;
    TVector3 boost = -dilepton.BoostVector();
    lPlus_boosted.Boost(boost);
   
    // cos(theta_l) = direction of l+ relative to dilepton direction
    TVector3 dileptonDir = dilepton.Vect().Unit();
    TVector3 lPlusDir = lPlus_boosted.Vect().Unit();
   
    return dileptonDir.Dot(lPlusDir);
}

// ============================================================================
// Classify photon origin
// ============================================================================
int GenDecayChain::classifyPhotonOrigin(const reco::Candidate* photon) const {
    if (!photon) return PhotonOrigin::pUnknown;
   
    const reco::Candidate* mother = findMother(photon);
   
    // Orphan photon (no mother)
    if (!mother) return PhotonOrigin::pOrphan;
   
    int absMomId = abs(mother->pdgId());
   
    // FSR from muon
    if (absMomId == 13) return PhotonOrigin::pFSR;
   
    // Direct from B hadron
    if (absMomId == 531 || absMomId == 511 || absMomId == 521 || absMomId == 541) {
        return PhotonOrigin::pFromB;
    }
   
    // From J/psi, phi, K*
    if (absMomId == 443 || absMomId == 333 || absMomId == 313 || absMomId == 323) {
        return PhotonOrigin::pFromResonance;
    }
   
    // From neutral mesons
    if (absMomId == 111 || absMomId == 221 || absMomId == 331) {
        return PhotonOrigin::pFromNeutral;
    }
   
    // Check grandmother for cascades
    const reco::Candidate* grandmother = findMother(mother);
    if (grandmother) {
        int absGmId = abs(grandmother->pdgId());
        if (absGmId == 531 || absGmId == 511) {
            if (absMomId == 111 || absMomId == 221 || absMomId == 331) {
                return PhotonOrigin::pFromNeutral;
            }
            return PhotonOrigin::pFromResonance;
        }
    }
   
    return PhotonOrigin::pUnknown;
}

bool GenDecayChain::isFromHardProcess(const reco::Candidate* particle) const {
    if (auto g = dynamic_cast<const reco::GenParticle*>(particle))
        return (g->isHardProcess() || g->fromHardProcessFinalState());
    if (auto q = dynamic_cast<const pat::PackedGenParticle*>(particle))
        return q->fromHardProcessFinalState();
    return false;
}


const reco::Candidate* GenDecayChain::findMother(const reco::Candidate* particle) const {
    if (!particle || particle->numberOfMothers() == 0) return nullptr;
    return particle->mother(0);
}


bool GenDecayChain::isAncestor(const reco::Candidate* ancestor,
                              const reco::Candidate* particle) const {
    if (!ancestor || !particle) return false;
   
    const reco::Candidate* current = particle;
    while (current) {
        if (current == ancestor) return true;
        current = findMother(current);
    }
    return false;
}


void GenDecayChain::sortPhotonsByPt() {
    std::sort(info_.photons.begin(), info_.photons.end(),
             [](const PhotonInfo& a, const PhotonInfo& b) {
                 return a.p4.Pt() > b.p4.Pt();
             });
}

// ============================================================================
// Truth matching: Match reco particle to gen particle
// ============================================================================
GenDecayChain::TruthMatchInfo GenDecayChain::matchToGen(
    const reco::Candidate& recoTrack,
    int expectedPdgId,
    int expectedMotherPdgId,
    int expectedGMotherPdgId,
    float deltaRCut,
    float deltaPtCut,
    const std::vector<const reco::Candidate*>* allowed
) const {
   
    TruthMatchInfo matchInfo;
   
    double minDeltaR = 999.;
    int bestMatchIdx = -1;
   
    // final-state particles only (no intermediate copies)
    for (size_t i = 0; i < finalState_.size(); ++i) {
        const reco::Candidate& genPart = *finalState_[i];
       
        if (expectedPdgId != 0 && abs(genPart.pdgId()) != abs(expectedPdgId)) {
            continue;
        }
       
        double dR = deltaR(genPart.eta(), genPart.phi(),
                          recoTrack.eta(), recoTrack.phi());
       
        if (dR < minDeltaR && dR < deltaRCut) {
            if (allowed && !belongsTo(&genPart, *allowed)) continue;
            float genPt = genPart.pt();
            float recoPt = recoTrack.pt();
            float ptDiff = std::abs(genPt - recoPt) / genPt;
           
            if (ptDiff < deltaPtCut) {
                minDeltaR = dR;
                bestMatchIdx = i;
            }
        }
    }
   
    if (bestMatchIdx >= 0) {
        const reco::Candidate& genPart = *finalState_[bestMatchIdx];
       
        matchInfo.genPdgId = genPart.pdgId();
        matchInfo.deltaR = minDeltaR;
        matchInfo.genIndex = bestMatchIdx;
        matchInfo.deltaPt = std::abs(genPart.pt() - recoTrack.pt()) / genPart.pt();
       
        if (genPart.numberOfMothers() > 0) {
            const reco::Candidate* mother = genPart.mother(0);
            if (mother) {
                matchInfo.genMotherPdgId = mother->pdgId();
               
                if (mother->numberOfMothers() > 0) {
                    const reco::Candidate* gmother = mother->mother(0);
                    if (gmother) {
                        matchInfo.genGMotherPdgId = gmother->pdgId();
                    }
                }
            }
        }
       
        bool motherOK = (expectedMotherPdgId == 0) ||
                       (abs(matchInfo.genMotherPdgId) == abs(expectedMotherPdgId));
        bool gmotherOK = (expectedGMotherPdgId == 0) ||
                        (abs(matchInfo.genGMotherPdgId) == abs(expectedGMotherPdgId));
       
        matchInfo.isMatched = motherOK && gmotherOK;
    }
   
    return matchInfo;
}


// ============================================================================
// Match complete topology
// ============================================================================
GenDecayChain::TopologyMatch GenDecayChain::matchTopology(
    const reco::Candidate& recoMu1,
    const reco::Candidate& recoMu2,
    const std::vector<const reco::Photon*>& recoPhotons
) const {
   
    TopologyMatch topoMatch;
   
    // Match muons (no need to pass genParticles!)
    // a reco object is matched if its gen match descends from the signal B of this event
    // (works for direct B -> mu mu gamma and for cascades via J/psi, eta, ...)
    auto fromSignalB = [this](const TruthMatchInfo& m) {
        return m.isMatched && m.genIndex >= 0 && isAncestor(BMeson_, finalState_[m.genIndex]);
    };
    topoMatch.mu1Info = matchMuonToGen(recoMu1);
    topoMatch.mu2Info = matchMuonToGen(recoMu2);
   
    topoMatch.mu1Matched = fromSignalB(topoMatch.mu1Info);
    topoMatch.mu2Matched = fromSignalB(topoMatch.mu2Info);
   
    // Match photons
    for (size_t i = 0; i < recoPhotons.size(); ++i) {
        if (!recoPhotons[i]) continue;
       
        TruthMatchInfo photonInfo = matchPhotonToGen(*recoPhotons[i]);
        topoMatch.photonInfo.push_back(photonInfo);
       
        if (i == 0 && fromSignalB(photonInfo)) topoMatch.photon1Matched = true;
        if (i == 1 && fromSignalB(photonInfo)) topoMatch.photon2Matched = true;
    }
   
    bool dimuonMatched = topoMatch.mu1Matched && topoMatch.mu2Matched;
    bool photonsMatched = (recoPhotons.size() == 0) ||
                         (recoPhotons.size() == 1 && topoMatch.photon1Matched) ||
                         (recoPhotons.size() >= 2 && topoMatch.photon1Matched && topoMatch.photon2Matched);
   
    topoMatch.isMatched = dimuonMatched && photonsMatched;
   
    if (topoMatch.isMatched && info_.isValid) {
        if ((info_.decayMode == kBs_MuMu_Gamma || info_.decayMode == kBd_MuMu_Gamma ||
             info_.decayMode == kBs_Jpsi_Gamma || info_.decayMode == kBd_Jpsi_Gamma) && recoPhotons.size() == 1) {
            topoMatch.decayModeMatched = true;
        }
        else if (info_.is4BodyDecay && recoPhotons.size() == 2) {
            topoMatch.decayModeMatched = true;
        }
    }
   
    return topoMatch;
}

int GenDecayChain::countMuonsInDecayChain(const reco::Candidate* particle) const {
    if (!particle) return 0;
   
    int count = 0;
    for (const reco::Candidate* dau : daughters(particle)) {
        int absId = abs(dau->pdgId());
        if (absId == 13) {
            count++;
        } else if (absId != 15 && !isOpenCharm(absId)) {
            count += countMuonsInDecayChain(dau);
        }
    }
    return count;
}

int GenDecayChain::photonIndex(const TruthMatchInfo& match) const {
    if (!match.isMatched || match.genIndex < 0) return -1;
    const reco::Candidate* fs = finalState_[match.genIndex];
    for (size_t k = 0; k < info_.photons.size(); ++k)
        if (info_.photons[k].particle && belongsTo(fs, {info_.photons[k].particle})) return k;
    return -1;
}

bool GenDecayChain::fromSignalB(const TruthMatchInfo& match) const {
    return match.isMatched && match.genIndex >= 0 && BMeson_ &&
           isAncestor(BMeson_, finalState_[match.genIndex]);
}
