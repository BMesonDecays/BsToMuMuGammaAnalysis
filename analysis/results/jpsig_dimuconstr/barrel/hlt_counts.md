# HLT path counts: B_s -> J/psi gamma, J/psi mass constraint

Sample: `BsToJPsiGamma_2022EE_dimuConstr1` (`~/bmmg/parquet_jpsig_dimuconstr`, `mmg` table)

Selection: `genMatched == 1`, `dimu_resonance == 1`, `pho_isEB == 1` (barrel photons)

Candidates: 414,725 in 414,639 events

| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |
|---|---:|---:|---:|---:|
| DoubleMu4_3_Jpsi | 298,014 | 71.9 | 297,992 | 71.9 |
| DoubleMu4_3_LowMass | 298,166 | 71.9 | 297,941 | 71.8 |
| DoubleMu4_Jpsi_NoVertexing | 259,213 | 62.5 | 259,173 | 62.5 |
| DoubleMu4_LowMass_Displaced | 209,585 | 50.5 | 209,467 | 50.5 |
| DoubleMu4_Jpsi_Displaced | 208,951 | 50.4 | 208,931 | 50.4 |
| DoubleMu4_JpsiTrkTrk_Displaced | 25,034 | 6.0 | 25,021 | 6.0 |
| DoubleMu4_3_Photon4_BsToMMG | 354 | 0.1 | 124 | 0.03 |
| DoubleMu4_3_Displaced_Photon4_BsToMMG | 201 | 0.05 | 84 | 0.02 |
| DoubleMu4_3_Bs | 120 | 0.03 | 1 | 0.0 |
| **Any of the above** | **306,432** | **73.9** | | |

Percentages are relative to all selected candidates.

## Comparison of the five most frequent paths

Same sample and selection. The comparison uses the event-level `trg_` flags. Together the five paths fire for 306,432 candidates (73.9%), the same as all nine paths.

### Overlaps

How often the column path fires when the row path fires (%):

| row / column | 3_Jpsi | 3_LowMass | Jpsi_NoVtx | LowMass_Disp | Jpsi_Disp |
|---|---:|---:|---:|---:|---:|
| DoubleMu4_3_Jpsi | 100 | 100.0 | 84.2 | 70.3 | 70.1 |
| DoubleMu4_3_LowMass | 99.9 | 100 | 84.2 | 70.3 | 70.1 |
| DoubleMu4_Jpsi_NoVertexing | 96.8 | 96.8 | 100 | 80.6 | 80.6 |
| DoubleMu4_LowMass_Displaced | 99.9 | 100.0 | 99.7 | 100 | 99.7 |
| DoubleMu4_Jpsi_Displaced | 100.0 | 100.0 | 100.0 | 100.0 | 100 |

Candidates that fire only this path, and none of the other four: 3_Jpsi 30, 3_LowMass 137, Jpsi_NoVertexing 8,157 (2.0%), LowMass_Displaced 0, Jpsi_Displaced 0.

### Combinations

1 = fired; order: 3_Jpsi, 3_LowMass, Jpsi_NoVtx, LowMass_Disp, Jpsi_Disp

| combination | candidates | % |
|---|---:|---:|
| 1 1 1 1 1 | 208,860 | 50.4 |
| 0 0 0 0 0 | 108,293 | 26.1 |
| 1 1 0 0 0 | 46,377 | 11.2 |
| 1 1 1 0 0 | 42,051 | 10.1 |
| 0 0 1 0 0 | 8,157 | 2.0 |
| all others | 987 | 0.2 |

### Kinematics of the accepted candidates (medians)

L_xy / σ = `dimu_lxyBS / dimu_lxyBSErr`

| | N | min muon p_T [GeV] | dimuon p_T [GeV] | L_xy / σ | dimuon vertex prob. | photon p_T [GeV] | fraction with min muon p_T > 4 GeV |
|---|---:|---:|---:|---:|---:|---:|---:|
| all | 414,725 | 4.94 | 14.3 | 28.7 | 0.47 | 14.0 | 0.74 |
| DoubleMu4_3_Jpsi | 298,014 | 5.39 | 15.3 | 28.8 | 0.48 | 14.3 | 0.85 |
| DoubleMu4_3_LowMass | 298,166 | 5.39 | 15.3 | 28.8 | 0.48 | 14.3 | 0.85 |
| DoubleMu4_Jpsi_NoVertexing | 259,213 | 5.84 | 16.4 | 29.3 | 0.46 | 14.6 | 0.999 |
| DoubleMu4_LowMass_Displaced | 209,585 | 5.84 | 16.4 | 31.6 | 0.53 | 14.7 | 0.999 |
| DoubleMu4_Jpsi_Displaced | 208,951 | 5.84 | 16.4 | 31.6 | 0.53 | 14.7 | 0.999 |
| none of the five | 108,293 | 3.85 | 11.3 | 28.4 | 0.46 | 13.2 | 0.43 |

### Observations

- **DoubleMu4_3_Jpsi and DoubleMu4_3_LowMass behave as one path here.** They agree for 99.9% of candidates. They accept muons down to about 3 GeV: only 85% of their candidates have both muons above 4 GeV.
- **DoubleMu4_Jpsi_NoVertexing requires both muons above 4 GeV.** 99.9% of its candidates have both muons above 4 GeV. It is mostly a subset of DoubleMu4_3_* (96.8%); 8,157 candidates (2%) fire only this path.
- **The two displaced paths are the same as each other (99.7%), and each is a subset of Jpsi_NoVertexing.** They have the same muon p_T as Jpsi_NoVertexing, but a higher median L_xy/σ and vertex probability. Their displacement and vertex cuts remove about 19% of the Jpsi_NoVertexing candidates.
- **Low muon p_T is the main reason none of the paths fires (26% of candidates).** Those candidates have a median minimum muon p_T of 3.85 GeV, and only 43% have both muons above 4 GeV. Their displacement is like the rest of the sample.
- **In practice there are three independent levels:** DoubleMu4_3_Jpsi (or DoubleMu4_3_LowMass), then DoubleMu4_Jpsi_NoVertexing, then DoubleMu4_Jpsi_Displaced.

## Purpose of DoubleMu4_Jpsi_NoVertexing

This section is based on general knowledge of the CMS B-physics triggers, not on this repository. The exact cuts and prescales still need to be checked against the 2022 HLT menu.

**What it selects:** two muons with p_T > 4 GeV and an opposite-charge dimuon mass in a J/ψ window. Unlike DoubleMu4_Jpsi_Displaced, it has no vertex fit and no displacement cuts: no vertex probability, no L_xy/σ, no pointing angle.

**What it is used for:**

1. **Measuring trigger efficiency.** The displaced path is the same selection plus vertex and displacement cuts. In data, the efficiency of those cuts can be measured on events taken with the NoVertexing path. The MC above fits this picture: the displaced paths are a 99.7–100% subset of NoVertexing, with the same muon p_T and only higher L_xy/σ and vertex probability.
2. **Collecting prompt J/ψ.** Prompt J/ψ fail the displacement cuts, so this path keeps them for cross-section and polarization measurements and calibration samples such as the muon momentum scale.

**Caveat for this analysis:** paths like this are normally heavily prescaled in collision data, because prompt J/ψ production has a large rate. MC has no prescales, so the 62.5% acceptance above overstates what data would give. Before using the path for signal selection or normalization, check its 2022 prescale, for example in CMS OMS or with `brilcalc trg --prescale --hltpath "HLT_DoubleMu4_Jpsi_NoVertexing_v*"`. The same check may be needed for DoubleMu4_3_Jpsi.

The path's definition contains an L1 filter module whose result the path ignores (`report.md`, 2026-11-05, P2.14). The trigger matching skips that module.

## HLT prescales in 2024 data

Checked with `brilcalc trg --prescale -r <run> --hltpath "HLT_DoubleMu4_*"` for six runs spread over the 2024 run range of the ParkingDoubleMuonLowMass ntuples: 378985, 380945, 382834, 384124, 385484, 386951. They cover prescale columns 1, 5, 6, 7 and 9, and path versions `_v22` to `_v26` (DoubleMu4_3_Jpsi). In run 380945 the column changes at lumisection 8, and the prescales stay the same.

| HLT path | HLT prescale |
|---|---:|
| DoubleMu4_3_LowMass | **1** (unprescaled) |
| DoubleMu4_LowMass_Displaced | **1** (unprescaled) |
| DoubleMu4_3_Jpsi | 20 |
| DoubleMu4_Jpsi_Displaced | 60 |
| DoubleMu4_Jpsi_NoVertexing | 240 |

The values are the same in all six runs and in every column. Six runs cannot rule out exceptions.

- **The J/ψ-specific paths are prescaled; their LowMass counterparts aren't.** In the barrel MC above, DoubleMu4_3_LowMass fires for the same candidates as DoubleMu4_3_Jpsi (99.9% overlap), and DoubleMu4_LowMass_Displaced for the same ones as DoubleMu4_Jpsi_Displaced. The LowMass paths give the same J/ψ γ acceptance with no prescale, so DoubleMu4_3_LowMass is the natural signal path for J/ψ γ.
- **DoubleMu4_Jpsi_NoVertexing keeps 1 event in 240,** which fits its role as a control path.
- **The L1 seeds have their own prescales.** All five paths share an OR of about 12 L1 dimuon seeds. In the first lumisection of the checked runs:
  - some seeds were unprescaled, e.g. `L1_DoubleMu4er2p0_SQ_OS_dR_Max1p6`, `L1_DoubleMu4p5_SQ_OS_dR_Max1p2`, `L1_DoubleMu0er1p4_SQ_OS_dR_Max1p4`;
  - some had prescale 100 or 1000;
  - some were off.

  An HLT prescale of 1 therefore means unprescaled for events that pass an unprescaled seed. Events with low-p_T muons that pass only the prescaled seeds are still effectively prescaled. Whether the seed prescales change between columns was not checked.
- **These are prescales of the paths, not of the dataset.** Which of the five paths feed ParkingDoubleMuonLowMass was not checked.

## Effective prescales including the L1 seeds

### L1 seeds and their prescales (2024)

From the same `brilcalc trg --prescale` output (six runs). The five paths do not share the same L1 seeds.

| L1 seed | 3_Jpsi, 3_LowMass, LowMass_Displaced | Jpsi_NoVertexing, Jpsi_Displaced | prescale, columns 1/5/6/7 | prescale, column 9 |
|---|:---:|:---:|---:|---:|
| L1_DoubleMu0er2p0_SQ_OS_dEta_Max1p6 | ✓ | | 100 | 100 |
| L1_DoubleMu0er2p0_SQ_OS_dEta_Max1p5 | ✓ | | 100 | 100 |
| L1_DoubleMu0er1p5_SQ_OS_dR_Max1p4 | ✓ | ✓ | off | 1 |
| L1_DoubleMu0er1p5_SQ_OS_dEta_Max1p2 | ✓ | | off | off |
| L1_DoubleMu0er1p4_SQ_OS_dR_Max1p4 | ✓ | ✓ | 1 | 1 |
| L1_DoubleMu0er1p4_SQ_OS_dEta_Max1p2 | ✓ | | 1000 | 1000 |
| L1_DoubleMu0er1p4_OQ_OS_dEta_Max1p6 | ✓ | | off | off |
| L1_DoubleMu3er2p0_SQ_OS_dR_Max1p6 | ✓ | | off | 1 |
| L1_DoubleMu4_SQ_OS_dR_Max1p2 | ✓ | ✓ | off | 1 |
| L1_DoubleMu4er2p0_SQ_OS_dR_Max1p6 | ✓ | | 1 | 1 |
| L1_DoubleMu4p5_SQ_OS_dR_Max1p2 | ✓ | ✓ | 1 | 1 |
| L1_DoubleMu5_SQ_OS_dR_Max1p6 | ✓ | | off | off |

Columns 1, 5, 6 and 7 have identical L1 prescales for these seeds. Column 9 (lower luminosity) was seen only in run 380945, from lumisection 8. The total prescale reported by brilcalc is HLT × the smallest L1 prescale (1), i.e. just the HLT prescale.

### Effective prescale estimated on the MC

The effective prescale depends on which seeds an event passes. It was estimated on the barrel MC signal above by applying each seed's cuts (muon p_T threshold, |η| range, opposite charge, ΔR or Δη between the muons) to the offline muons. For each candidate that fired the path, P(L1) = 1 − ∏(1 − 1/N_seed) over the enabled seeds it passes. Effective prescale = HLT prescale / ⟨P(L1)⟩.

| HLT path | HLT prescale | fired candidates passing an unprescaled L1 seed (cols 1/5/6/7) | effective prescale, cols 1/5/6/7 | effective prescale, col 9 |
|---|---:|---:|---:|---:|
| DoubleMu4_3_LowMass | 1 | 95.9% | **1.04** | 1.0 |
| DoubleMu4_LowMass_Displaced | 1 | 100.0% | **1.0** | 1.0 |
| DoubleMu4_3_Jpsi | 20 | 95.9% | **20.8** | 20.0 |
| DoubleMu4_Jpsi_Displaced | 60 | 97.7% | **61.4** | 60.0 |
| DoubleMu4_Jpsi_NoVertexing | 240 | 97.6% | **246** | 240.0 |

- **3_Jpsi and 3_LowMass:** about 4% of the fired candidates pass only the seeds prescaled by 100 or 1000. These are mostly lower-p_T muons with larger η or separation, covered only by the `DoubleMu0er2p0 … dEta` seeds.
- **Jpsi_NoVertexing and Jpsi_Displaced:** the roughly 2.4% that miss an unprescaled seed pass only seeds that are switched off in columns 1/5/6/7. Those events cannot be recorded there, so for these paths the L1 effect is a loss of signal rather than a prescale.
- **LowMass_Displaced is effectively unprescaled;** 3_LowMass comes very close (1.04).

### Caveats

- The emulation uses offline muons. Real L1 muons have worse p_T and η resolution and a different ΔR computation, so the 2–4% figures are approximate.
- The MC uses the 2022EE trigger menu, and the prescales come from 2024. The seed lists may not match exactly.
- The column 9 L1 prescales come from one run, and which columns 2024 mostly ran in was not checked. A year-wide effective prescale needs per-lumisection prescales weighted by luminosity (`brilcalc lumi --hltpath` over the full JSON).
