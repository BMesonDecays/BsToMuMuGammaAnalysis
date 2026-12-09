# HLT path counts: 2024 data, mmg, barrel photons

Sample: `Parking2024` (`~/bmmg/parquet_data2024/Parking2024`, `mmg` table, 231 part files)

Selection: `pho_isEB == 1`, `dimu_resonance == 1`, `phoMvaNoMu >= 0.8 and cosAlpha3D > 0.9 and dimu_vtxProb > 0.1 and dimu_lxyBS / dimu_lxyBSErr > 3`

Candidates: 42,882 in 42,877 events

| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |
|---|---:|---:|---:|---:|
| DoubleMu4_3_LowMass | 41,960 | 97.85 | 41,868 | 97.64 |
| DoubleMu4_LowMass_Displaced | 32,086 | 74.82 | 32,052 | 74.74 |
| DoubleMu4_JpsiTrkTrk_Displaced | 6,029 | 14.06 | 6,025 | 14.05 |
| DoubleMu4_3_Jpsi | 2,038 | 4.75 | 2,038 | 4.75 |
| DoubleMu4_Jpsi_Displaced | 530 | 1.24 | 530 | 1.24 |
| DoubleMu4_Jpsi_NoVertexing | 136 | 0.32 | 136 | 0.32 |
| DoubleMu4_3_Photon4_BsToMMG | 80 | 0.19 | 31 | 0.07 |
| DoubleMu4_3_Displaced_Photon4_BsToMMG | 53 | 0.12 | 23 | 0.05 |
| DoubleMu4_3_Bs | 32 | 0.07 | 0 | 0.00 |
| **Any of the above** | **41,968** | **97.87** | | |

Percentages are relative to all selected candidates.
