# HLT path counts: 2024 data, mmg, barrel photons

Sample: `Parking2024` (`~/bmmg/parquet_data2024/Parking2024`, `mmg` table, 231 part files)

Selection: `pho_isEB == 1`, `dimu_resonance == 1`

Candidates: 3,525,696 in 3,473,116 events

| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |
|---|---:|---:|---:|---:|
| DoubleMu4_3_LowMass | 3,392,348 | 96.22 | 3,315,904 | 94.05 |
| DoubleMu4_LowMass_Displaced | 1,738,403 | 49.31 | 1,714,115 | 48.62 |
| DoubleMu4_JpsiTrkTrk_Displaced | 586,065 | 16.62 | 583,718 | 16.56 |
| DoubleMu4_3_Jpsi | 166,611 | 4.73 | 166,003 | 4.71 |
| DoubleMu4_Jpsi_Displaced | 28,349 | 0.80 | 28,273 | 0.80 |
| DoubleMu4_3_Photon4_BsToMMG | 24,708 | 0.70 | 7,235 | 0.21 |
| DoubleMu4_Jpsi_NoVertexing | 12,972 | 0.37 | 12,920 | 0.37 |
| DoubleMu4_3_Displaced_Photon4_BsToMMG | 9,227 | 0.26 | 2,717 | 0.08 |
| DoubleMu4_3_Bs | 6,208 | 0.18 | 480 | 0.01 |
| **Any of the above** | **3,394,713** | **96.28** | | |

Percentages are relative to all selected candidates.
