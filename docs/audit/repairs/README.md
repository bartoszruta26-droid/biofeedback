# Rejestr napraw — punkt wznowienia 2026-12-03

Źródło: [audyt BF-001–BF-250](../../AUDIT_BIOFEEDBACK.md). Stan odnosi się do main `3ff565e16c5e5717448a558cefba7e45e97465d4` oraz wskazanych HEAD PR. Nie jest raportem walidacji klinicznej ani sprzętowej. Status scalony oznacza wyłącznie zakres faktycznie wdrożonej poprawki, nie pełne rozwiązanie wszystkich ograniczeń.

## Scalone weryfikowane poprawki

| ID | PR | Testowany HEAD | Commit scalenia | Dowód CI |
|---|---:|---|---|---|
| BF-031 | #294 | `ceb528004d22d739f4b3f99cc190b1e3d222c69b` | `e00282724546d2a2a91db2c4afff84e27171a846` | 3/3 CI; CTest 35/35 |
| BF-032 | #291 | `4741ece9a9e6798fa04a0a1a7c3795bda0263254` | `694b273eaa6ce67b8ba9c95bbf8c00b967299cfb` | 3/3 CI; CTest 35/35 |
| BF-022 | #292 | `a413cc5c5716824f9d766d5d9e5adbd65025b31a` | `778069a8a3932133858620c0707e79f4dbeb3964` | 5/5 CI; Nano and ADC rail regression PASS |
| BF-057 | #293 | `ad671c79d3ab33074307e66affab49d2cdb990c1` | `85e79ac9217c63bc7bc7548c5c97309115404b2e` | 3/3 CI; CTest 35/35 |
| BF-247 | #295 | `601ffc3980ce77cf739cc957aada6c2ac5a6a137` | `277edb38b655d83a9983f78301bd093d9fd838c8` | 3/3 CI; CTest 35/35 |
| BF-075 | #298 | `1ef3e2c8ce8a272b809dc81efa754184fa4da960` | `91130874921de55e77d3f226f3765ef04a91c287` | RED confirmed; GREEN 3/3, CTest 35/35 |
| BF-232 | #299 | `8ee4c3810a59447bd36d99d3790a9668ee610cc8` | `9b839ee6a5f3ec1b1b9809db3af8429405463ace` | RED confirmed; GREEN 3/3, CTest 35/35 |
| BF-246 | #296 | `b40130f461f58b28c4f6eb45499cd6e325ff7ada` | `7ecb14a9085d5a01ff39020c9853c21a0294a2c8` | 3/3 CI; CTest 35/35 |
| BF-248 | #301 | `b448c380156ff1392bdb3f5791c08094fb09e465` | `ff6be618368bba152571eceb57960c1c221875ed` | RED confirmed; GREEN 3/3 CI; source re-read |
| BF-072/073 | #297 | `52d7b8e68594f96aae26c9876af1ac79925d33a8` | `36e52349c66f84d48f9f4e83bbbfad0bb6abc1a4` | 3/3 CI; CTest 35/35; offscreen synthetic PTY regression passed |

| BF-076 | #304 | `41ff28f4dbd364a9c58228f315602b1b78a493ce` | `2abcb4f844c70d44ed99388bafb09f781cf35d0a` | RED confirmed; GREEN 3/3, CTest 35/35 |
| BF-233 | #302 | `5f60931036a812a96173769fa74712ec26534c29` | `3ff565e16c5e5717448a558cefba7e45e97465d4` | RED confirmed; GREEN 3/3, CTest 35/35 |

## Otwarte naprawy

| ID | PR | HEAD | Stan |
|---|---:|---|---|
| BF-025/026 | #305 | `2400a0305230098b2b2be253c996bfcbe1d8ae6a` | Prior GREEN 4/4; integrated BF-233 main, repeat CI 2/4 |
| BF-074 | #306 | `fdccc1ace7fd7fcaf8cc102d4eba2dec51bbb818` | RED confirmed; implementation saved and re-read, GREEN pending |
| BF-047 | #307 | `0d343643e5c49f0a34b01cb9ff36a82098f598fc` | RED confirmed; implementation saved and re-read, GREEN pending |

Wpisy szczegółowe są przechowywane oddzielnie (np. [BF-022](BF-022.md), [BF-057](BF-057.md), [BF-247](BF-247.md)), aby uniknąć konfliktów dopisywania do wspólnego audytu. [Checkpoint JSON](checkpoint.json) zawiera kolejkę wznowienia i dowody. Przed kolejną mutacją należy odświeżyć HEAD, PR i CI. Ograniczenia kliniczne, sprzętowe i platformowe nadal obowiązują.
