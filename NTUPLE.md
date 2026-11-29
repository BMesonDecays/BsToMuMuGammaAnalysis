# Ntuple of the `RadiativeAnalysis` module

Produced by `RadiativeAnalysis/test/runNtuplizer_cfg.py` from AOD or MiniAOD; the branches are the same for both. The MiniAOD differences are listed at the end. The output file (TFileService) contains the directory `bmmg/` with two trees:

| tree | entries | content |
|---|---|---|
| `bmmg/Events` | one per processed event (with `skim=1`: only events with a valid B candidate) | event-level scalars and collections stored as `std::vector` |
| `bmmg/RunInfo` | one per job | cross section, filter efficiency, number of processed and stored events |

**Skim** (`skim=1` in `runNtuplizer_cfg.py`, module parameter `onlyEventsWithCandidates`): an event is written only if at least one candidate of an enabled channel has a successful fit (`<p>fitOK = 1`) and, if `skimMinVtxProb` (`minCandidateVtxProb`) ≥ 0, `<p>vtxProb` above it. The stored events are unchanged; all their candidates are kept, including failed fits. Off by default.

Everything is stored, with no best-candidate choice:
- **Every** preselected muon, photon and dimuon.
- **Every** μμγ candidate in the pre-fit mass window.

Candidates point to their objects through indices. For example `mmg_mu1[i]` is an index into the `mu_*` vectors of the same event, and `mmg_pho[i]` is an index into `pho_*`. Missing values are −999 (float) or −1 (int). `MC` marks branches that only exist when `isMC=True`.

Units: GeV, cm, ns.

## Event: `evt_*`
| branch | type | description |
|---|---|---|
| `evt_run`, `evt_lumi`, `evt_event` | uint, uint, uint64 | event identification |
| `evt_nPV`, `evt_nGoodPV` | int | primary vertices, all / good (valid, not fake, ndof>4, \|z\|<24, ρ<2) |
| `evt_nPU`, `evt_nTruePU` (MC) | int, float | pile-up interactions (in-time) and true number of interactions |

## Beam spot `bs_*` and event primary vertex `pv_*`
- `bs_x/y/z`, `bs_xErr/yErr/zErr`, `bs_sigmaZ`, `bs_dxdz`, `bs_dydz`, `bs_widthX/Y`: the beam spot.
- `pv_x/y/z`, `pv_xErr/yErr/zErr`, `pv_chi2`, `pv_ndof`, `pv_nTracks`: the **first** vertex of `offlinePrimaryVertices`, i.e. the highest Σpt². The PV used for each candidate is in `mmg_pv*`.

## Trigger: `trg_*` and `mu_trg_*`
- `trg_<path>` (int): decision of `HLT_<path>_v*`. It is −1 if the path is not in the menu of the event.
- `mu_trg_<path>` (vector<int>, per muon): 1 if the muon matches the HLT muon objects of the path, i.e. ΔR < `triggerMatchDeltaR` (0.1) to a muon object of **every** terminal filter that stores muon objects. e/γ legs are skipped.

Paths (parameter `triggerPaths`): `DoubleMu4_3_Bs`, `DoubleMu4_3_Jpsi`, `DoubleMu4_3_LowMass`, `DoubleMu4_LowMass_Displaced`, `DoubleMu4_3_Photon4_BsToMMG`, `DoubleMu4_3_Displaced_Photon4_BsToMMG`, `DoubleMu4_JpsiTrkTrk_Displaced`, `DoubleMu4_Jpsi_NoVertexing`, `DoubleMu4_Jpsi_Displaced`.

## Muons: `mu_*` (vectors)
Preselection: global or tracker muon with an inner track, pt > `muonMinPt` (2 GeV), |η| < `muonMaxAbsEta` (2.4), MVA ≥ `muonMinMVA` (no cut by default).

| branch | description |
|---|---|
| `mu_index` | index in the `muons` collection |
| `mu_pt`, `mu_eta`, `mu_phi`, `mu_charge` | kinematics |
| `mu_mva` | Run-3 soft-muon MVA (`run3mvaid`, XGBoost); the legacy analysis cut was 0.83 |
| `mu_isGlobal`, `mu_isTracker`, `mu_isPF`, `mu_isLoose`, `mu_isMedium`, `mu_isSoft`, `mu_isGoodTMOneStationTight` | ID flags |
| `mu_highPurity`, `mu_trkLayers`, `mu_pixLayers`, `mu_validHits`, `mu_trkNormChi2`, `mu_validFraction` | inner track quality |
| `mu_dxyBS`, `mu_dxyBSErr`, `mu_dzBS` | inner-track impact parameters w.r.t. the beam spot |
| `mu_pfIsoChargedR03`, `mu_pfIsoNeutralR03`, `mu_pfIsoPhotonR03`, `mu_pfIsoPUR03` | PF isolation sums in a cone ΔR < 0.3 (`pfIsolationR03()`): charged hadrons from the PV, neutral hadrons, photons, charged hadrons from pile-up [GeV]; NaN if not available |
| `mu_pfRelIsoR03`, `mu_pfRelIsoR04` | relative PF isolation with the Δβ correction, (ch + max(0, nh + ph − 0.5 PU)) / pt, cones 0.3 and 0.4 |
| `mu_trkIsoR03` | tracker isolation: Σ pt of the tracks within ΔR < 0.3 (`isolationR03().sumPt`, the muon's own track excluded) |
| `mu_genPdgId`, `mu_genMotherPdgId`, `mu_genDR` (MC) | closest final-state gen muon (ΔR < 0.05, \|Δpt/pt\| < 0.5) |
| `mu_genFromSignalB` (MC) | the matched gen muon descends from the signal B of the event |

## Photons: `pho_*` (vectors)
Preselection: `gedPhotons` with a supercluster, E_SC > `photonMinSCEnergy` (1 GeV), \|η_SC\| < `photonMaxAbsSCEta` (2.5), MVA ≥ `photonMinMVA` (no cut by default).

| branch | description |
|---|---|
| `pho_index` | index in the photon collection |
| `pho_pt`, `pho_eta`, `pho_phi`, `pho_energy`, `pho_energyErr` | kinematics, energy uncertainty of the candidate |
| `pho_energyScale` | residual energy correction k applied to this photon in the `mmg`/`mmgg` candidates; 1 without a map |
| `pho_egmFactor` | EGM factor f applied in the candidates: the scale in data, 1 + σ_smear·g (g ~ N(0,1)) in MC; 1 without EGM corrections. The candidates use E·f/k; `pho_*` stay uncorrected, so the corrected energy is `pho_energy * pho_egmFactor / pho_energyScale` |
| `pho_egmScaleErr`, `pho_egmSmear`, `pho_egmSmearErr` | EGM relative scale uncertainty (escale), smearing σ and its uncertainty (esmear), filled in data and MC; 0 without EGM corrections |
| `pho_egmPostEE`, `pho_seedGain` | EGM era used (0 pre-EE, 1 post-EE, −1 none) and gain of the seed crystal (12, 6, 1; −1 if not evaluated) |
| `pho_fitEnergyErr` | energy uncertainty used in the kinematic fit (scaled, see `energyErrorScaleEB/EE`) |
| `pho_mva` | photon MVA (`PhotonMVAEstimatorRunIIIWinter22v1`), −99 if not available |
| `pho_tightId` | MVA ID working point 90% (`mvaPhoID-RunIIIWinter22-v1-wp90`), −1 if not available. The 90% efficiency target holds for photons above 10 GeV; at lower pt it is not validated. For the signal photons it is about 57%: the MVA isolation inputs (track sums in ΔR 0.3/0.4, HCAL) include the signal muons (report.md, 2026-11-21) |
| `pho_isEB`, `pho_isEE`, `pho_hasPixelSeed`, `pho_hasConversionTracks` | flags |
| `pho_hasClusterHits` | the supercluster has rechits (needed for the fit and for `pho_seedTime`) |
| `pho_scEnergy`, `pho_scRawEnergy`, `pho_scEta`, `pho_scPhi`, `pho_scEtaWidth`, `pho_scPhiWidth` | supercluster |
| `pho_r9`, `pho_sigmaIetaIeta`, `pho_sigmaIetaIphi`, `pho_sigmaIphiIphi`, `pho_hOverE` | full5x5 shower shapes; H/E from `hadronicOverEm()` (not full5x5) |
| `pho_pfIsoCharged`, `pho_pfIsoNeutral`, `pho_pfIsoPhoton` | PF isolation in a cone ΔR < 0.3 (`chargedHadronIso()`, `neutralHadronIso()`, `photonIso()`): charged hadrons (from the first PV of the collection), neutral hadrons, photons; the photon's own footprint excluded [GeV] |
| `pho_trkIsoR03` | Σ pt of the tracks in a hollow cone 0.04 < ΔR < 0.3 (`trkSumPtHollowConeDR03()`) |
| `pho_ecalPFClusterIso`, `pho_hcalPFClusterIso` | ECAL / HCAL PF-cluster isolation (ΔR < 0.3) |
| `pho_seedTime` | time of the seed crystal [ns]; NaN if the seed or its rechit is not available |
| `pho_fitInputStatus` | can the photon enter the kinematic fit: 0 yes; 1 no rechits; 2 energy not positive/finite; 3 energy uncertainty not positive/finite; 4 degenerate cluster covariance (no two independent position measurements perpendicular to the photon, e.g. a cluster one crystal wide; only with `clusterMinSigma=0,0`: by default, since after v3, these photons get a minimum position uncertainty of 0.25 cm (EB) / 0.40 cm (EE) and are fitted, see `pho_clusterDegenerate`). Candidates with a photon of status ≠ 0 are not fitted (`<p>fitOK = 0`) |
| `pho_clusterDegenerate` | the cluster position covariance is degenerate perpendicular to the photon (one crystal, or crystals in one row/column of the supercluster; independent of `clusterMinSigma`): 1 yes, 0 no, −1 not computable (no rechits). These compact clusters have a worse energy resolution (report.md 2026-11-23) |
| `pho_genPdgId`, `pho_genMotherPdgId`, `pho_genDR`, `pho_genFromSignalB` (MC) | closest final-state gen photon (ΔR < 0.1, \|Δpt/pt\| < 0.5) |

**Isolation of the B products (`mu_*Iso*`, `pho_*Iso*`):** these are the standard object isolations; they do not
remove the other products of the B. In signal MC (gen-matched μμγ) the two muons are within ΔR < 0.3 of each other in
~40% of the candidates, and the photon is within ΔR < 0.3 of a muon in ~75%. So `mu_trkIsoR03` often contains the other
muon, `mu_pfIsoPhotonR03` the signal photon, and `pho_trkIsoR03` the muon tracks. The PF charged-hadron sums do not
contain muons. The candidate branches `<p><d>IsoCh` / `<p><d>IsoNeu` are the isolations with the B products removed.

## Dimuons: `dimu_*` (vectors)
Every opposite-sign pair of selected muons that do not share muon segments.

| branch | description |
|---|---|
| `dimu_mu1`, `dimu_mu2` | indices into `mu_*`; `mu1` is the positive muon |
| `dimu_mass`, `dimu_pt`, `dimu_eta`, `dimu_phi`, `dimu_deltaR` | kinematics from the muon momenta |
| `dimu_resonance` | 0 non-resonant, 1 J/ψ (2.9–3.3), 2 ψ(2S) (3.55–3.8), 3 φ (0.97–1.07) |
| `dimu_vtxValid`, `dimu_vtxProb`, `dimu_vtxChi2`, `dimu_vtxNdof`, `dimu_vtxX/Y/Z` | Kalman vertex of the two inner tracks |
| `dimu_lxyBS`, `dimu_lxyBSErr` | transverse displacement of the vertex from the beam spot (beam slope included; the error includes the BS width) |
| `dimu_cosAlphaBS` | cos of the transverse angle between the displacement and the dimuon momentum |
| `dimu_dca` | distance of closest approach of the two tracks [cm]: the two points are found by `ClosestApproachInRPhi` (closest in the transverse plane), and their **3D** separation is stored |
| `dimu_isCowboy` | 1 if Δφ(μ⁺, μ⁻) > 0 |

## Conversions: `conv_*` (vectors, if `doMuMuConvGamma` or `doChiC`)
- **AOD:** `allConversions`: two opposite-charge tracks, a valid vertex with probability > `conversionMinVertexProb` (1e-6), pair pt > `conversionMinPt` (0.5 GeV).
- **MiniAOD:** `oniaPhotonCandidates:conversions` (`pat::CompositeCandidate` of `OniaPhotonConversionProducer`, with full copies of the two tracks as userData `track0`/`track1`): pair pt > `conversionMinPt`. The producer has already selected `allConversions` with ρ(vertex) > 1.5 cm, quality `highPurity` and `generalTracksOnly`, compatible innermost hits of the two tracks, and no two conversions sharing a track (the one with the best vertex χ² is kept). The vertex χ² is not stored, so `conversionMinVertexProb` is not applied. On the same signal MC events it keeps about 60% of the events that have a signal-B conversion in `allConversions`. In the 2022 PromptReco MiniAOD the product is missing in about 10% of the events (`evt_convAvailable = 0`; these events have no conversions).
- In both formats the e⁺e⁻ pair is refitted to a common vertex with a colinearity constraint (equal φ and θ at the vertex, `ColinearityKinematicConstraint`, as in the reco `ConversionVertexFinder`). There is no zero-mass constraint; the fitted photon mass is ≈ 1 MeV (2mₑ for colinear tracks).

- `evt_convAvailable` (int, per event): 1 if the input conversion collection exists in the event.
- `conv_index`: index in the collection.
- Parameter `conversionMomentumError` (default 0): relative momentum error added along the refitted photon momentum before the B fit (the track errors do not include bremsstrahlung). Not used by default: it calibrates the `mmcg` mass pull but degrades the mass resolution (report.md, 2026-11-21).
- Parameter `mmcgPointingInVertexFit` (default false): `mmcg` B fit with the pointing constraint inside the common-vertex fit (`KinematicConstrainedVertexFitter` + `MultiTrackPointingKinematicConstraint`, daughters refitted); the `vtxOnly*` branches still come from the plain vertex fit. Not better than the default (report.md, 2026-11-21).
- `conv_fitOK`: 1 if the refit succeeded; `conv_fitProb`: its χ² probability (−1 if it failed).
- `conv_pt`, `conv_eta`, `conv_phi`: from the refitted photon, or from the pair momentum of the input collection if the refit failed. **Not** corrected for the energy scale.
- PSet `egmScaleSmearing` (cfg option `egmSS`, default 1): EGM photon energy scale (data) and smearing (MC) from the 2022 Et-dependent correctionlib files on cvmfs (`POG/EGM/2022_Summer22{,EE}/photonSS_EtDependent.json.gz`; `EGMScaleSmearing.h`). Data: the era from the run (post-EE from run 359022). MC (pre-EE conditions only): each event is pre-EE with probability `mcPreEEFraction` = 0.23 (luminosity fraction of 2022 C+D), by a hash of the event number; the Gaussian number is a hash of (event, photon index, seed), so the result is reproducible. With `smearingInEnergyError` (default) the energy uncertainty of the corrected photon is √(σ² + (σ_smear E)²). Applied before the residual correction k. The corrections are derived above ~20 GeV (first pt bin 0–40 GeV) and for the 22Sep2023 ReReco of 2022 C–E: our 10–20 GeV photons and PromptReco data are outside their validated range.
- Parameter `photonScaleMap` (cfg option `phoScaleMap`; default `BsToMuMuGammaAnalysis/RadiativeAnalysis/data/photon_scale_2022.json`, applied to data and MC; `none`: no correction): residual correction of the ECAL photons, k = E_reco/E_gen at the peak from the signal MC (`analysis/scripts/photon_scale.py`, report.md 2026-11-29), binned in the reconstructed pt and the supercluster \|η\| (no iteration), clamped to the outer bins. The candidates use a copy of the photon with the energy (and the P4) and its uncertainty divided by k (prefit mass, mass window, kinematic fit, `phoFitPt`, ...); the selection, the photon MVAs and `pho_*` use the original photon.
- `conv_scale`: the energy scale s applied to this conversion in `mmcg` (p → p/s); 1 without a scale map. The corrected pt is `conv_pt / conv_scale`.
- Parameter `conversionScaleMap` (cfg option `convScaleMap`; default `BsToMuMuGammaAnalysis/RadiativeAnalysis/data/conv_scale_2022.json`, the 2022 data map, applied to data and MC as in AN-2023/035; `none`: no correction): JSON map of `analysis/scripts/conv_scale.py`, binned in the true photon pt (pt_est) and \|η\|. The scale of a conversion is the bin value at \|η\| and pt_reco/s (one iteration: s from the bin of pt_reco), clamped to the outer bins. The `mmcg` candidates use the corrected photon (prefit mass, mass window, B vertex fit with the momentum and its covariance scaled by 1/s, `convFitPt`, ...); `conv_*` and `chic_*` stay uncorrected (the χ_c block is the calibration sample).
- `conv_vtxX/Y/Z`, `conv_vtxRho`: the conversion vertex of the input collection; `conv_vtxProb`: its χ² probability (AOD; −1 in MiniAOD).
- `conv_flags` (MiniAOD; −1 in AOD): userInt `flags` of `oniaPhotonCandidates`. Bits: 1 track–PV compatibility, 2 compatible inner hits, 4 "high purity" (vertex probability > 5·10⁻⁴, track χ²/ndof < 10, ndof ≥ 3, positive signed impact parameters, −0.25 < distance of minimum approach < 1 cm), 8 π⁰ rejected (the pair with a PF photon in 130–140 MeV), 16 in the large π⁰ window (110–160 MeV); `flags / 32 % 8` is the conversion algorithm, `flags / 256` the enum value of the last set quality among generalTracksOnly … ecalMatched2Track.
- `conv_trkPlusPt`, `conv_trkMinusPt`: the two tracks.
- `conv_genPdgId`, `conv_genMotherPdgId`, `conv_genDR`, `conv_genFromSignalB` (MC): gen photon match (ΔR < 0.1, \|Δpt/pt\| < 0.5).

## Kaon tracks: `trk_*` (vectors, if `doMuMuKK`)
Only the tracks used in at least one `mmkk_` candidate.
- `trk_index`: index in `generalTracks`.
- `trk_pt`, `trk_eta`, `trk_phi`, `trk_charge`.
- `trk_dxyBS`, `trk_dzBS`, `trk_normChi2`, `trk_validHits`, `trk_pixLayers`.
- `trk_genPdgId`, `trk_genMotherPdgId`, `trk_genDR`, `trk_genFromSignalB` (MC): gen kaon match (ΔR < 0.05, \|Δpt/pt\| < 0.5).

## B candidates: `mmg_*`, `mmcg_*`, `mmgg_*`, `mmkk_*` (vectors)
Every dimuon with a valid vertex combined with the legs of the channel, if the pre-fit mass is in the window. Each channel can be switched off (`doMuMuGamma`, `doMuMuConvGamma`, `doMuMuGammaGamma`, `doMuMuKK`).

| prefix | channel | legs (index branches) | pre-fit B window | fit daughters |
|---|---|---|---|---|
| `mmg_` | B → μμγ, ECAL photon | `pho` → `pho_*` | 4–7 GeV | μ⁺, μ⁻, γ (cluster) |
| `mmcg_` | B → μμγ, converted photon | `conv` → `conv_*` | 4–7 GeV | μ⁺, μ⁻, γ (e⁺e⁻ refit) |
| `mmgg_` | B → μμγγ (J/ψ η, J/ψ π⁰, …) | `pho1`, `pho2` → `pho_*` | 4–7 GeV; m(γγ) in 0.05–1.1 | μ⁺, μ⁻, γ, γ (clusters) |
| `mmkk_` | B_s → J/ψ φ (normalisation) | `trk1` (K⁺), `trk2` (K⁻) → `trk_*` | 4.9–5.9 GeV; J/ψ dimuons only; m(KK) in 0.99–1.05 | μ⁺, μ⁻, K⁺, K⁻ |

Kaon candidates are high-purity tracks with pt > 0.7 GeV, ΔR < 1.5 to the dimuon and \|Δz\| < 1 cm to the dimuon vertex.

**PV choice:** `<p>pv` is the vertex closest to the line through the dimuon vertex along the pre-fit B momentum (lowest DCA).

**Kinematic fit:** `MMGVertexFit::fitParticles`, done in two steps:
1. A vertex fit of all daughters. ECAL photons are measured by their cluster position and energy.
2. A pointing constraint to `<p>pv`.

Fits that fail, or that diverge (non-finite χ², mass > 100 GeV, |p| > 10 TeV), give `<p>fitOK = 0` with −999 for every fit quantity.

| branch (`<p>` = prefix) | description |
|---|---|
| `<p>dimu`, `<p>mu1`, `<p>mu2`, `<p>pv`, leg branches | indices: dimuon, μ⁺, μ⁻ (into `mu_*`), PV (into the PV collection), legs (see the table) |
| `<p>pvX/Y/Z` | position of the chosen PV |
| `<p>prefitMass`, `<p>prefitPt`, `<p>prefitEta`, `<p>prefitPhi` | B from the reconstructed momenta |
| `<p>xMass` (two-leg channels) | pre-fit mass of the non-dimuon system: m(γγ) or m(KK) |
| `<p>fitOK` | the fit succeeded |
| `<p>mass`, `<p>massErr`, `<p>pt`, `<p>eta`, `<p>phi` | fitted B |
| `<p>fitDimuonMass` | dimuon mass from the fitted muons. For J/ψ channels use `<p>mass − <p>fitDimuonMass + 3.0969` (J/ψ-constrained mass approximation; there is no mass constraint in the fit) |
| `<p>vtxProb`, `<p>vtxChi2`, `<p>vtxNdof` | of the fitted vertex (including the pointing constraint); a cut like `vtxProb > 1e-3` removes badly fitted candidates |
| `<p>svX/Y/Z`, `<p>svXErr/YErr/ZErr` | fitted decay vertex |
| `<p>mu1Fit*`, `<p>mu2Fit*`, `<p><leg>Fit*` (Pt, Eta, Phi) | fitted daughters |
| `<p>l3d`, `<p>l3dErr`, `<p>lxy`, `<p>lxyErr` | PV–SV distance in 3D and transverse, with errors |
| `<p>cosAlpha3D`, `<p>cosAlpha2D` | cos of the angle between (SV − PV) and the fitted momentum |
| `<p>pointingAngle` | angle [rad] between the fitted momentum and SV − PV **after** the pointing constraint; ≈ 0 when the constraint is satisfied. Fits that did not converge can leave up to π (anti-parallel). Since `cosAlpha3D` is computed from the constrained fit, it mostly encodes this residual. Suggested cut: `pointingAngle < 1e-2`. NaN without a fit |
| `<p>vtxOnlyChi2`, `<p>vtxOnlyNdof`, `<p>vtxOnlyProb` | stage 1 of the fit: the common-vertex fit of the daughters, before the pointing constraint |
| `<p>cosAlpha3DVtxOnly` | cos of the angle between (SV − PV) and the B momentum of the stage-1 fit (unconstrained pointing, the geometric quantity to use as a BDT feature) |
| `<p>ct3D`, `<p>ct2D` | ct = m (d·p)/\|p\|², and transverse m (d_T·p_T)/p_T², with d = SV − PV (signed) and m = m(B_s) PDG. For B_d multiply by m(B_d)/m(B_s). |
| `<p>ct3DErr`, `<p>ct2DErr` | propagated from the full covariance of the fitted state (SV position, momentum and correlations) and the PV covariance |
| `<p>helicity` | cos θ of the non-dimuon system (γ, γγ, KK) in the B rest frame w.r.t. the B direction |
| `<p>coplanarity` | angle between the (μ⁺, μ⁻) plane and the (X, B) plane |
| `<p>cosThetaL` | cos θ of μ⁺ in the dimuon rest frame w.r.t. the dimuon direction |
| `<p>isolation` | pt(B) / (pt(B) + Σ pt of charged PV tracks with pt > 0.9 GeV within ΔR < 0.7, excluding the tracks of the candidate) |
| `<p>pvNTracks`, `<p>pvSumPt`, `<p>pvVecSumPt` | tracks of the candidate's PV (`<p>pv`; weight > 0.5 in its fit, see "PV tracks" below), **without the tracks of the candidate** (muons, conversion tracks, kaons): their number, the scalar sum Σ pt, and the magnitude of the vector sum \|Σ p⃗_T\| [GeV] |
| `<p>mu1InPV`, `<p>mu2InPV` | 1 if the inner track of μ⁺ / μ⁻ is a track of the candidate's PV (weight > 0.5; MiniAOD: packed candidate associated to that PV with `UsedInFitTight`) |
| `<p><d>IsoCh`, `<p><d>IsoNeu`, for the daughters `<d>` = `mu1`, `mu2` and the legs (`pho`; `pho1`, `pho2`; `conv`; `trk1`, `trk2`) | isolation of each daughter **with the B products removed**, cone ΔR < 0.3 around the daughter [GeV]. `IsoCh`: Σ pt of the tracks of the candidate's PV (as `<p>pvSumPt`) with pt > 0.5 GeV, without all tracks of the candidate. `IsoNeu`: Σ pt of the PF photons and neutral hadrons with pt > 0.5 GeV (AOD `particleFlow`, MiniAOD `packedPFCandidates`), without the PF candidates of the candidate's photons (their footprint: AOD `particleBasedIsolation:gedPhotons`, MiniAOD `pat::Photon::associatedPackedPFCandidates`) and, for muons and tracks, without those within ΔR < 0.01. No pile-up correction. For `mmcg`, the ECAL deposits of the conversion electrons are not removed from `IsoNeu`. Parameters `isolationCone`, `isolationMinChargedPt`, `isolationMinNeutralPt` |
| `<p><leg>MvaNoMu`, `<p><leg>TightIdNoMu` (photon channels: `mmg_pho…`; `mmgg_pho1…`, `mmgg_pho2…`) | photon MVA (`PhotonMVAEstimatorRunIIIWinter22v1`, as `pho_mva`) recomputed **without the contributions of the candidate's μ1 and μ2** (`PhotonMVANoMuons`), and its wp90 decision (cuts 0.0440 EB / −0.2495 EE, as `pho_tightId`). The muon inner-track pt is removed from `trkSumPtSolidConeDR04` and `trkSumPtHollowConeDR03` with the official track selection (exact); the muon HCAL deposit (`calEnergy().had` at its HCAL impact point) from `hcalPFClusterIso` (ΔR < 0.3 of the SC, EE MVA only) and `hcalOverEcal` (ΔR < 0.15), approximately; residuals clipped at 0. Equal to `pho_mva` when nothing is removed. Signal wp90 efficiency about 0.77 instead of 0.59 (report.md, 2026-11-21). −99 / −1 if `photonMVANoMuons = False` |
| `<p>maxTrackCompatibility` | highest Kalman vertex probability of the two muons plus one other PV track (pt > 0.9, not a track of the candidate) |
| `<p>genMatched` (MC) | the muons and all legs match gen particles that descend from the signal B. Partially reconstructed decays also count (e.g. `mmg` with one photon of J/ψ η: its mass is below the B mass). A π⁰ whose two photons are merged in one cluster is usually not matched (photon energy ≫ gen photon) |

## χ_c → J/ψ γ(conversion): `chic_*` (vectors, if `doChiC`; `channels=...,chic`)

Calibration sample for the energy scale of the converted photons (report.md, 2026-11-21). Every J/ψ dimuon (`dimu_resonance == 1`, valid vertex) is combined with every conversion of `conv_*`; candidates with Q = m(μμγ) − m(μμ) < `chicMaxQ` (1 GeV) are stored. There is no kinematic fit: the masses use the dimuon momentum (sum of the muon momenta) and the conversion momentum `conv_pt/eta/phi` (the refitted photon, massless), i.e. the photon energy that enters `mmcg`. The peaks are χ_c0 / χ_c1 / χ_c2 at Q = 318 / 414 / 459 MeV; a photon energy scale s moves the peaks to about s·Q. The scale is measured from these candidates by `analysis/scripts/conv_scale.py` (tables from `analysis/config/convert_chic.yaml`; analysis/README.md).
- `chic_dimu`, `chic_conv`: indices into `dimu_*` and `conv_*`.
- `chic_mass` = m(μμγ), `chic_q` = Q, `chic_pt`, `chic_eta` of the μμγ system.
- `chic_phoDCA`, `chic_phoDCAxy`: 3D / transverse distance of the photon line (through the conversion vertex along the photon momentum) from the dimuon vertex [cm]; small for a photon from the J/ψ vertex.
- `chic_phoFlight`: (conversion vertex − dimuon vertex) · p̂_γ [cm], > 0 if the conversion is downstream of the dimuon vertex.
- With `onlyEventsWithCandidates` (skim), events with a χ_c candidate are kept if `chicInSkim` (default true).

## Generator: `gen_*` (MC)
From `GenDecayChain`, using the B (B_s or B_d) with two muons among its descendants (open-charm hadrons and τ are not followed). In MiniAOD the final-state particles, in particular the photons of π⁰/η/η′ decays that `prunedGenParticles` drops, come from `packedGenParticles`.
- **Status:**
  - `gen_valid`: a B was found.
  - `gen_decayMode`: the `DecayMode` enum in `GenChain.h` (1 B_s→μμγ, 10 B_d→μμγ, 2/3 J/ψγ, 7–9 / 12–14 J/ψ π⁰/η/η′, …). Extra photons are treated as FSR.
  - `gen_B_pdgId`, `gen_isSignal` (μμγ modes), `gen_is3Body`, `gen_is4Body`, `gen_hasJpsi`.
  - `gen_neutralMesonPdgId` (π⁰/η/η′, 0 if none), `gen_vectorMesonPdgId` (φ/K*, 0 if none).
- **B:** `gen_B_pt/eta/phi/mass`, `gen_B_ct2D`, `gen_B_ct3D`, `gen_B_lxy`, production vertex `gen_pvX/Y/Z`, decay vertex `gen_svX/Y/Z`.
- **Muons:** `gen_muPlus_*`, `gen_muMinus_*` (pt, eta, phi), `gen_dimuonMass`.
- **Angles and masses:** `gen_helicity`, `gen_coplanarity`, `gen_cosThetaL`, `gen_triBodyMass` (3-body decays); `gen_diphotonMass` (two leading photons), `gen_fourBodyMass`, `gen_helicity4`, `gen_coplanarity4` (4-body decays). −999 if not applicable.
- **Photons:** `gen_pho_pt/eta/phi/origin/motherPdgId` (vectors, all photons of the decay ordered by pt). The origin codes are in `PhotonOrigin` in `GenChain.h`: 1 from B, 2 from resonance, 3 from neutral meson, 4 FSR, …

## RunInfo
- `xsec`, `xsecErr`: generator cross section [pb], an inverse-variance weighted mean over the runs.
- `filterEff`, `filterEffErr`: filter efficiency, merged over all luminosity blocks.
- `nEvents`: processed events (all of them, also with the skim). Use it for the normalisation.
- `nEventsStored`: entries written to `Events` (= `nEvents` without the skim).
- `lumiEquivalent`, `lumiEquivalentErr`: nEvents / (xsec · filterEff) [pb⁻¹].
- Data: −1, except `nEvents`.

## Differences from the legacy ntuple (`RadiativeAnalysisLegacy`, tree `BMMGTree`, removed in P7.4)
- **Candidates:**
  - All candidates are stored. The legacy ntuple kept one "best" muon pair, chosen by vertex probability after an MVA > 0.83 cut and a 100 µm displacement cut, plus one photon closest in ΔR (MVA > −0.07).
  - The pre-fit window is 4–7 GeV instead of 4.5–6.0.
  - EE photons are included.
- **Branches:**
  - The suffix scheme (`_mmrecog_`, …) is replaced by prefixes and index links.
  - The leading-two photon and PF-candidate blocks and the supercluster/rechit dump are not stored; `pho_*` covers the selected photons.
  - Channels: the legacy suffixes `_mmconvg_`, `_mmrecogg_` and `_mmkk_` are now `mmcg_`, `mmgg_` and `mmkk_`.
  - μμKK uses only J/ψ dimuons.
  - The conversion fit uses the e⁺e⁻ pair refitted with a colinearity constraint as one photon particle. There is no J/ψ mass constraint (use `fitDimuonMass`).
- **Event PV:** `pv_*` is the first vertex (highest Σpt²); the legacy ntuple used the highest scalar Σpt.
- **ct:** the legacy `BsCt3D` was m·|SV−PV|/|p| (unsigned, not projected), with an error that ignored the momentum uncertainty. The pull 68% width on signal MC goes from about 1.7 to 1.27.

## MiniAOD input (`dataFormat=MINIAOD`)
The same ntuple is written; the inputs differ:

| | AOD | MiniAOD |
|---|---|---|
| muons, photons | `muons`, `gedPhotons` | `slimmedMuons`, `slimmedPhotons` (pat objects, through `edm::View`) |
| primary vertices | `offlinePrimaryVertices` | `offlineSlimmedPrimaryVertices` |
| PV tracks (isolation, track compatibility) | tracks of the fit of the candidate's PV with weight > 0.5 | `packedPFCandidates` + `lostTracks` with track details and `pvAssociationQuality() == UsedInFitTight` (weight > 0.5 in the fit of the associated PV) |
| kaon tracks (`trk_*`, `trk_index`) | `generalTracks` (index in that collection) | pseudo-tracks of the charged `packedPFCandidates` + `lostTracks` (index in that list) |
| conversions (`conv_*`) | `allConversions` | `oniaPhotonCandidates:conversions` (BPH low-energy conversions, preselected; see "Conversions") |
| ECAL rechits | `reducedEcalRecHitsEB/EE` | `reducedEgamma:reducedEB/EERecHits` (only around e/γ objects: `pho_hasClusterHits` can be 0) |
| trigger matching | `hltTriggerSummaryAOD`: muon objects of every terminal muon filter of the path | `slimmedPatTrigger`: HLT muon objects associated with the last filter of the path |
| gen, pile-up | `genParticles`, `addPileupInfo` | `prunedGenParticles` + `packedGenParticles` (final state), `slimmedAddPileupInfo` |
