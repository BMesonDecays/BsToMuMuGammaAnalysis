# HLT path counts: 2024 data, mmg, barrel photons

Sample: `Parking2024` (`~/bmmg/parquet_data2024/Parking2024`, `mmg` table, 231 part files)

Selection: `pho_isEB == 1`, `dimu_resonance == 1`, `phoMvaNoMu >= 0.8`

Candidates: 81,263 in 81,232 events

| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |
|---|---:|---:|---:|---:|
| DoubleMu4_3_LowMass | 78,198 | 96.23 | 77,813 | 95.75 |
| DoubleMu4_LowMass_Displaced | 34,198 | 42.08 | 34,117 | 41.98 |
| DoubleMu4_JpsiTrkTrk_Displaced | 6,540 | 8.05 | 6,530 | 8.04 |
| DoubleMu4_3_Jpsi | 3,830 | 4.71 | 3,826 | 4.71 |
| DoubleMu4_Jpsi_Displaced | 554 | 0.68 | 554 | 0.68 |
| DoubleMu4_3_Photon4_BsToMMG | 249 | 0.31 | 92 | 0.11 |
| DoubleMu4_Jpsi_NoVertexing | 245 | 0.30 | 245 | 0.30 |
| DoubleMu4_3_Displaced_Photon4_BsToMMG | 83 | 0.10 | 30 | 0.04 |
| DoubleMu4_3_Bs | 73 | 0.09 | 1 | 0.00 |
| **Any of the above** | **78,216** | **96.25** | | |

Percentages are relative to all selected candidates.
