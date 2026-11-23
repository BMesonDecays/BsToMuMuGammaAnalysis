// ClusterCovStudy: why the cluster position covariance of some photons is not positive definite, the input of
// the photon measurement model of the B fit (MMGVertexFit::clusterCovariance, EcalClusterTools::covariancesXYZ).
//
// covariancesXYZ is the log-weighted spread of the crystal positions in the 5x5 window around the seed:
// w_i = max(0, w0 + ln(E_i f_i / E_5x5)), w0 = 4.7, E_i the rechit energy, f_i the fraction of the crystal in the
// supercluster. Crystals contribute only if they are in the supercluster, have a rechit in the (reduced) collection
// and carry more than e^-4.7 = 0.9% of E_5x5. The analyzer repeats this loop crystal by crystal and stores, per
// photon, which crystals contribute, the 3x3 covariance, its projection on the plane perpendicular to the photon
// (e_phi, e_theta, as the fit uses it), unscaled and scaled, the input status of MMGVertexFit, and for photons
// matched to the B_s -> mu mu gamma signal photon the residual of the cluster position from the line of the
// generated photon (to test a regularisation of the covariance offline).
//
// One TTree entry per photon of the collection (photons with pt > minPt), flag 'matched' for the signal photon.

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
#include "DataFormats/EcalRecHit/interface/EcalRecHitCollections.h"
#include "DataFormats/EcalDetId/interface/EBDetId.h"
#include "DataFormats/EcalDetId/interface/EEDetId.h"
#include "DataFormats/Math/interface/deltaR.h"
#include "Geometry/CaloTopology/interface/CaloTopology.h"
#include "Geometry/CaloGeometry/interface/CaloGeometry.h"
#include "Geometry/Records/interface/CaloGeometryRecord.h"
#include "Geometry/Records/interface/CaloTopologyRecord.h"
#include "RecoEcal/EgammaCoreTools/interface/EcalClusterLazyTools.h"
#include "RecoCaloTools/Navigation/interface/CaloRectangle.h"
#include "BsToMuMuGammaAnalysis/RadiativeAnalysis/interface/MMGVertexFit.h"

#include "TTree.h"
#include "TMatrixD.h"

#include <cmath>
#include <set>

namespace {
  // the photon of a B_s -> mu+ mu- gamma decay (hardest photon among the daughters), or nullptr
  const reco::Candidate* signalPhoton(const std::vector<reco::GenParticle>& gen) {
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
        return gamma;
    }
    return nullptr;
  }
}  // namespace

class ClusterCovStudy : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit ClusterCovStudy(const edm::ParameterSet&);
  void analyze(const edm::Event&, const edm::EventSetup&) override;

private:
  edm::EDGetTokenT<std::vector<reco::GenParticle>> genToken_;
  edm::EDGetTokenT<edm::View<reco::Photon>> photonToken_;
  edm::EDGetTokenT<EcalRecHitCollection> ebToken_, eeToken_;
  edm::ESGetToken<CaloTopology, CaloTopologyRecord> topoToken_;
  edm::ESGetToken<CaloGeometry, CaloGeometryRecord> geoToken_;
  EcalClusterLazyToolsBase::ESGetTokens lazyTokens_;
  double minPt_, w0_;
  MMGVertexFit fitScaled_;

  TTree* t_;
  // event and photon
  unsigned long long event_;
  int matched_, isEB_, nSCHits_, nBC_, status_;
  float pt_, eta_, phi_, energy_, energyErr_, r9_, genE_;
  // crystals of the 5x5 window: in the supercluster, with a rechit, with E*f > 0, with w > 0; distinct rows and
  // columns (eta/phi in EB, x/y in EE) of the crystals with w > 0; largest weight fraction
  int nInSC_, nRecHit_, nPos_, nW_, nRowsW_, nColsW_;
  // the same with all crystals of the 5x5 window (fraction 1, as the full5x5 / noZS shower shapes)
  int nW5_, nRowsW5_, nColsW5_;
  float e5x5_, eSeed_, maxWFrac_;
  // 3x3 covariance [cm^2] (xx, yy, zz, xy, xz, yz); projection on (e_phi, e_theta) unscaled and scaled
  float c_[6];
  float pPP_, pTT_, pPT_, sPP_, sTT_, sPT_;
  // covariance from all crystals of the 5x5 window (noZS covariancesXYZ), projected, unscaled
  float fPP_, fTT_, fPT_;
  // signal photon: residual of the cluster position from the generated photon line along e_phi, e_theta [cm]
  float resPhi_, resTheta_;
};

ClusterCovStudy::ClusterCovStudy(const edm::ParameterSet& ps)
    : genToken_(consumes<std::vector<reco::GenParticle>>(ps.getParameter<edm::InputTag>("genParticles"))),
      photonToken_(consumes<edm::View<reco::Photon>>(ps.getParameter<edm::InputTag>("photons"))),
      ebToken_(consumes<EcalRecHitCollection>(ps.getParameter<edm::InputTag>("ebRecHits"))),
      eeToken_(consumes<EcalRecHitCollection>(ps.getParameter<edm::InputTag>("eeRecHits"))),
      topoToken_(esConsumes()),
      geoToken_(esConsumes()),
      lazyTokens_(consumesCollector()),
      minPt_(ps.getParameter<double>("minPt")),
      w0_(ps.getParameter<double>("w0")),
      // the error scale factors of the ntuplizer (RadiativeAnalysis.cc defaults)
      fitScaled_({0.16, 0.165, 1.2}, {0.20, 0.24, 1.3}) {
  usesResource("TFileService");
  edm::Service<TFileService> fs;
  t_ = fs->make<TTree>("t", "photon cluster covariance");
  t_->Branch("event", &event_);
  t_->Branch("matched", &matched_);
  t_->Branch("isEB", &isEB_);
  t_->Branch("pt", &pt_);
  t_->Branch("eta", &eta_);
  t_->Branch("phi", &phi_);
  t_->Branch("energy", &energy_);
  t_->Branch("energyErr", &energyErr_);
  t_->Branch("r9", &r9_);
  t_->Branch("genE", &genE_);
  t_->Branch("nSCHits", &nSCHits_);
  t_->Branch("nBC", &nBC_);
  t_->Branch("status", &status_);
  t_->Branch("nInSC", &nInSC_);
  t_->Branch("nRecHit", &nRecHit_);
  t_->Branch("nPos", &nPos_);
  t_->Branch("nW", &nW_);
  t_->Branch("nRowsW", &nRowsW_);
  t_->Branch("nColsW", &nColsW_);
  t_->Branch("nW5", &nW5_);
  t_->Branch("nRowsW5", &nRowsW5_);
  t_->Branch("nColsW5", &nColsW5_);
  t_->Branch("e5x5", &e5x5_);
  t_->Branch("eSeed", &eSeed_);
  t_->Branch("maxWFrac", &maxWFrac_);
  t_->Branch("cxx", &c_[0]);
  t_->Branch("cyy", &c_[1]);
  t_->Branch("czz", &c_[2]);
  t_->Branch("cxy", &c_[3]);
  t_->Branch("cxz", &c_[4]);
  t_->Branch("cyz", &c_[5]);
  t_->Branch("pPP", &pPP_);
  t_->Branch("pTT", &pTT_);
  t_->Branch("pPT", &pPT_);
  t_->Branch("sPP", &sPP_);
  t_->Branch("sTT", &sTT_);
  t_->Branch("sPT", &sPT_);
  t_->Branch("fPP", &fPP_);
  t_->Branch("fTT", &fTT_);
  t_->Branch("fPT", &fPT_);
  t_->Branch("resPhi", &resPhi_);
  t_->Branch("resTheta", &resTheta_);
}

void ClusterCovStudy::analyze(const edm::Event& ev, const edm::EventSetup& es) {
  const auto& gen = ev.get(genToken_);
  const auto& photons = ev.get(photonToken_);
  const EcalRecHitCollection& eb = ev.get(ebToken_);
  const EcalRecHitCollection& ee = ev.get(eeToken_);
  const CaloTopology& topo = es.getData(topoToken_);
  const CaloGeometry& geo = es.getData(geoToken_);
  EcalClusterLazyTools lazy(ev, lazyTokens_.get(es), ebToken_, eeToken_);

  const reco::Candidate* gpho = signalPhoton(gen);
  // the reco photon closest to the signal photon (dR < 0.1)
  int iMatch = -1;
  double best = 0.1;
  if (gpho)
    for (size_t i = 0; i < photons.size(); ++i) {
      const double dr = reco::deltaR(photons[i], *gpho);
      if (dr < best) {
        best = dr;
        iMatch = i;
      }
    }

  event_ = ev.id().event();
  for (size_t i = 0; i < photons.size(); ++i) {
    const reco::Photon& pho = photons[i];
    if (pho.pt() < minPt_ || pho.superCluster().isNull())
      continue;
    matched_ = int(i) == iMatch;
    isEB_ = pho.isEB();
    pt_ = pho.pt();
    eta_ = pho.eta();
    phi_ = pho.phi();
    energy_ = pho.energy();
    energyErr_ = pho.getCorrectedEnergyError(pho.getCandidateP4type());
    r9_ = pho.full5x5_r9();
    genE_ = matched_ ? gpho->energy() : -1.f;
    const reco::SuperCluster& sc = *pho.superCluster();
    const auto& hf = sc.hitsAndFractions();
    nSCHits_ = hf.size();
    nBC_ = sc.clustersSize();
    status_ = nSCHits_ ? fitScaled_.photonInputStatus(pho, lazy) : int(MMGVertexFit::kNoClusterHits);

    nInSC_ = nRecHit_ = nPos_ = nW_ = nRowsW_ = nColsW_ = nW5_ = nRowsW5_ = nColsW5_ = 0;
    e5x5_ = eSeed_ = maxWFrac_ = 0.f;
    for (float& c : c_)
      c = NAN;
    pPP_ = pTT_ = pPT_ = sPP_ = sTT_ = sPT_ = fPP_ = fTT_ = fPT_ = NAN;
    resPhi_ = resTheta_ = NAN;
    if (hf.empty()) {
      t_->Fill();
      continue;
    }
    const EcalRecHitCollection& hits = pho.isEB() ? eb : ee;
    // the seed and E_5x5 as in covariancesXYZ (EcalClusterTools: maximum of the supercluster hits)
    const DetId seed = EcalClusterTools::getMaximum(hf, &hits).first;
    e5x5_ = lazy.e5x5(*sc.seed());
    eSeed_ = EcalClusterTools::recHitEnergy(seed, &hits);
    std::set<int> rows, cols, rows5, cols5;
    double wsum = 0., wmax = 0.;
    CaloRectangle rect{-2, 2, -2, 2};
    for (auto const& id : rect(seed, topo)) {
      float frac = 0.f;
      for (const auto& p : hf)
        if (p.first == id) {
          frac = p.second;
          break;
        }
      if (frac > 0.f)
        ++nInSC_;
      const bool hasHit = hits.find(id) != hits.end();
      if (hasHit)
        ++nRecHit_;
      const float e5 = EcalClusterTools::recHitEnergy(id, &hits);
      if (e5 > 0.f && w0_ + std::log(e5 / e5x5_) > 0.) {
        ++nW5_;
        rows5.insert(id.subdetId() == EcalBarrel ? EBDetId(id).ieta() : EEDetId(id).ix());
        cols5.insert(id.subdetId() == EcalBarrel ? EBDetId(id).iphi() : EEDetId(id).iy());
      }
      const float e = EcalClusterTools::recHitEnergy(id, &hits) * frac;
      if (e <= 0.f)
        continue;
      ++nPos_;
      const double w = std::max(0.0, w0_ + std::log(e / e5x5_));
      if (w <= 0.)
        continue;
      ++nW_;
      wsum += w;
      wmax = std::max(wmax, w);
      if (id.subdetId() == EcalBarrel) {
        rows.insert(EBDetId(id).ieta());
        cols.insert(EBDetId(id).iphi());
      } else {
        rows.insert(EEDetId(id).ix());
        cols.insert(EEDetId(id).iy());
      }
    }
    nRowsW_ = rows.size();
    nColsW_ = cols.size();
    nRowsW5_ = rows5.size();
    nColsW5_ = cols5.size();
    maxWFrac_ = wsum > 0. ? wmax / wsum : 0.;

    const TMatrixD cov = lazy.covariancesXYZ(sc);
    c_[0] = cov(0, 0);
    c_[1] = cov(1, 1);
    c_[2] = cov(2, 2);
    c_[3] = cov(0, 1);
    c_[4] = cov(0, 2);
    c_[5] = cov(1, 2);
    const double ph = pho.phi(), th = pho.theta();
    const double ePhi[3] = {-std::sin(ph), std::cos(ph), 0.};
    const double eTh[3] = {std::cos(th) * std::cos(ph), std::cos(th) * std::sin(ph), -std::sin(th)};
    auto proj = [](const TMatrixD& m, const double* a, const double* b) {
      double s = 0.;
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
          s += a[i] * m(i, j) * b[j];
      return s;
    };
    pPP_ = proj(cov, ePhi, ePhi);
    pTT_ = proj(cov, eTh, eTh);
    pPT_ = proj(cov, ePhi, eTh);
    const TMatrixD full = noZS::EcalClusterTools::covariancesXYZ(sc, &hits, &topo, &geo, w0_);
    fPP_ = proj(full, ePhi, ePhi);
    fTT_ = proj(full, eTh, eTh);
    fPT_ = proj(full, ePhi, eTh);
    const TMatrixD scaled = fitScaled_.clusterCovariance(pho, lazy);
    sPP_ = proj(scaled, ePhi, ePhi);
    sTT_ = proj(scaled, eTh, eTh);
    sPT_ = proj(scaled, ePhi, eTh);
    if (matched_) {
      // displacement of the cluster from the generated photon line, perpendicular to the generated photon
      const double d[3] = {pho.caloPosition().x() - gpho->vx(), pho.caloPosition().y() - gpho->vy(),
                           pho.caloPosition().z() - gpho->vz()};
      const double gp = gpho->phi(), gt = gpho->theta();
      const double gPhi[3] = {-std::sin(gp), std::cos(gp), 0.};
      const double gTh[3] = {std::cos(gt) * std::cos(gp), std::cos(gt) * std::sin(gp), -std::sin(gt)};
      resPhi_ = d[0] * gPhi[0] + d[1] * gPhi[1] + d[2] * gPhi[2];
      resTheta_ = d[0] * gTh[0] + d[1] * gTh[1] + d[2] * gTh[2];
    }
    t_->Fill();
  }
}

DEFINE_FWK_MODULE(ClusterCovStudy);
