// PhotonEnergyStudy: the energy response of the B_s -> mu mu gamma signal photon, for every energy estimate that the
// photon and its supercluster carry, against the generated photon energy.
//
// Energy estimates (see 2012.06888, Sec. 6.1, and CMSSW GEDPhotonProducer / SCEnergyCorrectorSemiParm):
//   - superCluster()->rawEnergy():       sum of the crystal energies x fractions of the SC (no correction);
//                                         + preshowerEnergy() in EE
//   - superCluster()->energy() == superCluster()->correctedEnergy(): SC (step 1) regression, mean x rawEnergy
//   - superCluster()->seed()->energy():   energy of the seed cluster (calibrated PF cluster)
//   - getCorrectedEnergy(ecal_standard):  = SC energy
//   - getCorrectedEnergy(ecal_photons):   old parametric photon correction (EcalClusterEnergyCorrection)
//   - getCorrectedEnergy(regression1/2):  photon regression (EGRegressionModifierV3, Run 3 forests trained for
//                                         5 < E_T < 300 GeV); regression2 is the candidate p4: energy()
//   - full5x5 e3x3, e5x5, maxEnergyXtal:  crystal sums around the seed
//   - pat::Photon::seedEnergy():          regression input, MINIAOD only
//   - the sum of the SC rechits x fractions in the (reduced) rechit collection, as a check of rawEnergy
//
// One TTree entry per generated signal photon (also unmatched ones, so the efficiency and the threshold bias can be
// studied). The reco photon is the closest one in dR < maxDR, with no cut on pt or on the energy ratio. The gen
// energy of other stable particles near the photon (from the same pp collision, pileup is not in the gen record)
// is summed in a window |deta| < 0.05, |dphi| < 0.3 (the mustache SC size) and in a cone dR < 0.1.

#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "CommonTools/UtilAlgos/interface/TFileService.h"
#include "DataFormats/Common/interface/View.h"
#include "DataFormats/HepMCCandidate/interface/GenParticle.h"
#include "DataFormats/EgammaCandidates/interface/Photon.h"
#include "DataFormats/PatCandidates/interface/Photon.h"
#include "DataFormats/EcalRecHit/interface/EcalRecHitCollections.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "DataFormats/Math/interface/deltaR.h"
#include "DataFormats/Math/interface/deltaPhi.h"
#include "SimDataFormats/PileupSummaryInfo/interface/PileupSummaryInfo.h"

#include "TTree.h"

#include <cmath>

namespace {
  // B_s -> mu+ mu- gamma: the B and its hardest photon daughter, or nullptrs
  std::pair<const reco::Candidate*, const reco::Candidate*> signalDecay(const std::vector<reco::GenParticle>& gen) {
    for (const auto& p : gen) {
      if (std::abs(p.pdgId()) != 531)
        continue;
      bool muP = false, muM = false;
      const reco::Candidate* gamma = nullptr;
      int nOther = 0;
      for (size_t i = 0; i < p.numberOfDaughters(); ++i) {
        const reco::Candidate* c = p.daughter(i);
        if (c->pdgId() == -13)
          muP = true;
        else if (c->pdgId() == 13)
          muM = true;
        else if (c->pdgId() == 22) {
          if (!gamma || c->pt() > gamma->pt())
            gamma = c;
        } else
          ++nOther;
      }
      if (muP && muM && gamma && nOther == 0)
        return {&p, gamma};
    }
    return {nullptr, nullptr};
  }
}  // namespace

class PhotonEnergyStudy : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit PhotonEnergyStudy(const edm::ParameterSet&);
  void analyze(const edm::Event&, const edm::EventSetup&) override;

private:
  edm::EDGetTokenT<std::vector<reco::GenParticle>> genToken_;
  edm::EDGetTokenT<edm::View<reco::Candidate>> stableGenToken_;
  edm::EDGetTokenT<edm::View<reco::Photon>> photonToken_;
  edm::EDGetTokenT<EcalRecHitCollection> ebToken_, eeToken_;
  edm::EDGetTokenT<double> rhoToken_;
  edm::EDGetTokenT<std::vector<PileupSummaryInfo>> puToken_;
  edm::EDGetTokenT<std::vector<reco::Vertex>> pvToken_;
  double maxDR_;

  TTree* t_;
  unsigned long long event_;
  int nPU_, nPV_;
  float rho_;
  // generated photon
  float genE_, genPt_, genEta_, genPhi_, genMuDR_;
  // other stable gen particles in the SC window: e/gamma, neutral hadrons, charged hadrons; and in dR < 0.1 (all)
  float othEM_, othNH_, othCH_, othCone_;
  // reco photon
  int matched_, nPho_, isEB_, p4type_, hasPixelSeed_, hasConvTracks_, nBC_, nSCHits_, nSCHitsFound_;
  float dR_, pt_, eta_, phi_, energy_, energyErr_;
  float eEcalStd_, eEcalPho_, eReg1_, eReg2_, eReg1Err_, eReg2Err_, eEcalPhoErr_;
  float scE_, scCorrE_, scCorrEErr_, scRawE_, scPSE_, scSeedE_, scEta_, scEtaW_, scPhiW_, patSeedE_, recHitSum_;
  float e3x3_, e5x5_, eMax_, r9_, sieie_, hoe_, mva_;
};

PhotonEnergyStudy::PhotonEnergyStudy(const edm::ParameterSet& ps)
    : genToken_(consumes<std::vector<reco::GenParticle>>(ps.getParameter<edm::InputTag>("genParticles"))),
      stableGenToken_(consumes<edm::View<reco::Candidate>>(ps.getParameter<edm::InputTag>("stableGenParticles"))),
      photonToken_(consumes<edm::View<reco::Photon>>(ps.getParameter<edm::InputTag>("photons"))),
      ebToken_(consumes<EcalRecHitCollection>(ps.getParameter<edm::InputTag>("ebRecHits"))),
      eeToken_(consumes<EcalRecHitCollection>(ps.getParameter<edm::InputTag>("eeRecHits"))),
      rhoToken_(consumes<double>(ps.getParameter<edm::InputTag>("rho"))),
      puToken_(consumes<std::vector<PileupSummaryInfo>>(ps.getParameter<edm::InputTag>("pileup"))),
      pvToken_(consumes<std::vector<reco::Vertex>>(ps.getParameter<edm::InputTag>("vertices"))),
      maxDR_(ps.getParameter<double>("maxDR")) {
  usesResource("TFileService");
  edm::Service<TFileService> fs;
  t_ = fs->make<TTree>("t", "signal photon energy response");
  t_->Branch("event", &event_);
  t_->Branch("nPU", &nPU_);
  t_->Branch("nPV", &nPV_);
  t_->Branch("rho", &rho_);
  t_->Branch("genE", &genE_);
  t_->Branch("genPt", &genPt_);
  t_->Branch("genEta", &genEta_);
  t_->Branch("genPhi", &genPhi_);
  t_->Branch("genMuDR", &genMuDR_);
  t_->Branch("othEM", &othEM_);
  t_->Branch("othNH", &othNH_);
  t_->Branch("othCH", &othCH_);
  t_->Branch("othCone", &othCone_);
  t_->Branch("matched", &matched_);
  t_->Branch("nPho", &nPho_);
  t_->Branch("dR", &dR_);
  t_->Branch("isEB", &isEB_);
  t_->Branch("p4type", &p4type_);
  t_->Branch("hasPixelSeed", &hasPixelSeed_);
  t_->Branch("hasConvTracks", &hasConvTracks_);
  t_->Branch("nBC", &nBC_);
  t_->Branch("nSCHits", &nSCHits_);
  t_->Branch("nSCHitsFound", &nSCHitsFound_);
  t_->Branch("pt", &pt_);
  t_->Branch("eta", &eta_);
  t_->Branch("phi", &phi_);
  t_->Branch("energy", &energy_);
  t_->Branch("energyErr", &energyErr_);
  t_->Branch("eEcalStd", &eEcalStd_);
  t_->Branch("eEcalPho", &eEcalPho_);
  t_->Branch("eEcalPhoErr", &eEcalPhoErr_);
  t_->Branch("eReg1", &eReg1_);
  t_->Branch("eReg1Err", &eReg1Err_);
  t_->Branch("eReg2", &eReg2_);
  t_->Branch("eReg2Err", &eReg2Err_);
  t_->Branch("scE", &scE_);
  t_->Branch("scCorrE", &scCorrE_);
  t_->Branch("scCorrEErr", &scCorrEErr_);
  t_->Branch("scRawE", &scRawE_);
  t_->Branch("scPSE", &scPSE_);
  t_->Branch("scSeedE", &scSeedE_);
  t_->Branch("scEta", &scEta_);
  t_->Branch("scEtaW", &scEtaW_);
  t_->Branch("scPhiW", &scPhiW_);
  t_->Branch("patSeedE", &patSeedE_);
  t_->Branch("recHitSum", &recHitSum_);
  t_->Branch("e3x3", &e3x3_);
  t_->Branch("e5x5", &e5x5_);
  t_->Branch("eMax", &eMax_);
  t_->Branch("r9", &r9_);
  t_->Branch("sieie", &sieie_);
  t_->Branch("hoe", &hoe_);
  t_->Branch("mva", &mva_);
}

void PhotonEnergyStudy::analyze(const edm::Event& ev, const edm::EventSetup&) {
  const auto& gen = ev.get(genToken_);
  const auto [bs, gpho] = signalDecay(gen);
  if (!gpho)
    return;
  const auto& stable = ev.get(stableGenToken_);
  const auto& photons = ev.get(photonToken_);
  const EcalRecHitCollection& eb = ev.get(ebToken_);
  const EcalRecHitCollection& ee = ev.get(eeToken_);

  event_ = ev.id().event();
  rho_ = ev.get(rhoToken_);
  nPV_ = ev.get(pvToken_).size();
  nPU_ = -1;
  for (const auto& pu : ev.get(puToken_))
    if (pu.getBunchCrossing() == 0)
      nPU_ = pu.getTrueNumInteractions();

  genE_ = gpho->energy();
  genPt_ = gpho->pt();
  genEta_ = gpho->eta();
  genPhi_ = gpho->phi();
  genMuDR_ = 99.f;
  for (size_t i = 0; i < bs->numberOfDaughters(); ++i)
    if (std::abs(bs->daughter(i)->pdgId()) == 13)
      genMuDR_ = std::min<float>(genMuDR_, reco::deltaR(*bs->daughter(i), *gpho));

  // other stable gen particles near the photon (the signal photon and its decay products excluded by kinematics)
  othEM_ = othNH_ = othCH_ = othCone_ = 0.f;
  for (const auto& c : stable) {
    if (c.status() != 1)
      continue;
    const int id = std::abs(c.pdgId());
    if (id == 12 || id == 14 || id == 16 || id == 13)
      continue;
    // the signal photon itself (packedGenParticles are stored with reduced precision)
    if (id == 22 && std::abs(c.energy() - genE_) < 1e-2 * genE_ && reco::deltaR(c, *gpho) < 1e-2)
      continue;
    const double dr = reco::deltaR(c, *gpho);
    if (dr < 0.1)
      othCone_ += c.energy();
    if (std::abs(c.eta() - gpho->eta()) > 0.05 || std::abs(reco::deltaPhi(c.phi(), gpho->phi())) > 0.3)
      continue;
    if (id == 22 || id == 11)
      othEM_ += c.energy();
    else if (c.charge() == 0)
      othNH_ += c.energy();
    else
      othCH_ += c.energy();
  }

  // the closest reco photon
  nPho_ = photons.size();
  int iMatch = -1;
  double best = maxDR_;
  for (size_t i = 0; i < photons.size(); ++i) {
    const double dr = reco::deltaR(photons[i], *gpho);
    if (dr < best) {
      best = dr;
      iMatch = i;
    }
  }
  matched_ = iMatch >= 0;
  dR_ = matched_ ? best : -1.f;
  isEB_ = p4type_ = hasPixelSeed_ = hasConvTracks_ = nBC_ = nSCHits_ = nSCHitsFound_ = -1;
  pt_ = eta_ = phi_ = energy_ = energyErr_ = NAN;
  eEcalStd_ = eEcalPho_ = eReg1_ = eReg2_ = eReg1Err_ = eReg2Err_ = eEcalPhoErr_ = NAN;
  scE_ = scCorrE_ = scCorrEErr_ = scRawE_ = scPSE_ = scSeedE_ = scEta_ = scEtaW_ = scPhiW_ = patSeedE_ = NAN;
  recHitSum_ = e3x3_ = e5x5_ = eMax_ = r9_ = sieie_ = hoe_ = mva_ = NAN;
  if (matched_) {
    const reco::Photon& pho = photons[iMatch];
    isEB_ = pho.isEB();
    p4type_ = pho.getCandidateP4type();
    hasPixelSeed_ = pho.hasPixelSeed();
    hasConvTracks_ = pho.hasConversionTracks();
    pt_ = pho.pt();
    eta_ = pho.eta();
    phi_ = pho.phi();
    energy_ = pho.energy();
    energyErr_ = pho.getCorrectedEnergyError(pho.getCandidateP4type());
    eEcalStd_ = pho.getCorrectedEnergy(reco::Photon::ecal_standard);
    eEcalPho_ = pho.getCorrectedEnergy(reco::Photon::ecal_photons);
    eEcalPhoErr_ = pho.getCorrectedEnergyError(reco::Photon::ecal_photons);
    eReg1_ = pho.getCorrectedEnergy(reco::Photon::regression1);
    eReg1Err_ = pho.getCorrectedEnergyError(reco::Photon::regression1);
    eReg2_ = pho.getCorrectedEnergy(reco::Photon::regression2);
    eReg2Err_ = pho.getCorrectedEnergyError(reco::Photon::regression2);
    e3x3_ = pho.full5x5_e3x3();
    e5x5_ = pho.full5x5_e5x5();
    eMax_ = pho.full5x5_maxEnergyXtal();
    r9_ = pho.full5x5_r9();
    sieie_ = pho.full5x5_sigmaIetaIeta();
    hoe_ = pho.hadronicOverEm();
    if (const auto* pat = dynamic_cast<const pat::Photon*>(&pho)) {
      patSeedE_ = pat->seedEnergy();
      if (pat->hasUserFloat("PhotonMVAEstimatorRunIIIWinter22v1Values"))
        mva_ = pat->userFloat("PhotonMVAEstimatorRunIIIWinter22v1Values");
    }
    if (pho.superCluster().isNonnull()) {
      const reco::SuperCluster& sc = *pho.superCluster();
      scE_ = sc.energy();
      scCorrE_ = sc.correctedEnergy();
      scCorrEErr_ = sc.correctedEnergyUncertainty();
      scRawE_ = sc.rawEnergy();
      scPSE_ = sc.preshowerEnergy();
      scEta_ = sc.eta();
      scEtaW_ = sc.etaWidth();
      scPhiW_ = sc.phiWidth();
      nBC_ = sc.clustersSize();
      if (sc.seed().isAvailable())
        scSeedE_ = sc.seed()->energy();
      const auto& hf = sc.hitsAndFractions();
      nSCHits_ = hf.size();
      nSCHitsFound_ = 0;
      double sum = 0.;
      for (const auto& [id, f] : hf) {
        const EcalRecHitCollection& hits = id.subdetId() == EcalBarrel ? eb : ee;
        const auto it = hits.find(id);
        if (it == hits.end())
          continue;
        ++nSCHitsFound_;
        sum += it->energy() * f;
      }
      recHitSum_ = sum;
    }
  }
  t_->Fill();
}

DEFINE_FWK_MODULE(PhotonEnergyStudy);
