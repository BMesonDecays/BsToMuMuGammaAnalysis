# HLT path counts: 2024 data, mmg, barrel photons

Sample: `Parking2024` (`~/bmmg/parquet_data2024/Parking2024`, `mmg` table, 231 part files)

Selection: `pho_isEB == 1`, `dimu_resonance == 1`, `phoMvaNoMu >= 0.8 and cosAlpha3D > 0.9 and dimu_vtxProb > 0.1 and dimu_lxyBS / dimu_lxyBSErr >= 5`

Candidates: 38,388 in 38,386 events

| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |
|---|---:|---:|---:|---:|
| DoubleMu4_3_LowMass | 37,629 | 98.02 | 37,560 | 97.84 |
| DoubleMu4_LowMass_Displaced | 29,446 | 76.71 | 29,417 | 76.63 |
| DoubleMu4_JpsiTrkTrk_Displaced | 4,593 | 11.96 | 4,591 | 11.96 |
| DoubleMu4_3_Jpsi | 1,820 | 4.74 | 1,820 | 4.74 |
| DoubleMu4_Jpsi_Displaced | 486 | 1.27 | 486 | 1.27 |
| DoubleMu4_Jpsi_NoVertexing | 122 | 0.32 | 122 | 0.32 |
| DoubleMu4_3_Photon4_BsToMMG | 68 | 0.18 | 27 | 0.07 |
| DoubleMu4_3_Displaced_Photon4_BsToMMG | 49 | 0.13 | 21 | 0.05 |
| DoubleMu4_3_Bs | 24 | 0.06 | 0 | 0.00 |
| **Any of the above** | **37,636** | **98.04** | | |

Percentages are relative to all selected candidates.
