# Rejestr napraw — punkt wznowienia 2026-12-02

Źródło: [audyt BF-001–BF-250](../../AUDIT_BIOFEEDBACK.md). Stan odnosi się do main `9b839ee6a5f3ec1b1b9809db3af8429405463ace` oraz wskazanych HEAD PR. Nie jest raportem walidacji klinicznej ani sprzętowej. Status scalony oznacza wyłącznie zakres faktycznie wdrożonej poprawki, nie pełne rozwiązanie wszystkich ograniczeń.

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

## Otwarte naprawy

| ID | PR | HEAD | Stan |
|---|---:|---|---|
| BF-246 | #296 | `bda805af6379db72b5adc9af002a932aba1325f7` | CI 1/3; combined BF-247 regression pending |
| BF-072-073 | #297 | `319bcc7c99f38ad3dbe7ad3b20c65e2424aa04fc` | CI 3/3; dynamic GUI validation pending |

Wpisy szczegółowe są przechowywane oddzielnie (np. [BF-022](BF-022.md), [BF-057](BF-057.md), [BF-247](BF-247.md)), aby uniknąć konfliktów dopisywania do wspólnego audytu. [Checkpoint JSON](checkpoint.json) zawiera kolejkę wznowienia i dowody. Przed kolejną mutacją należy odświeżyć HEAD, PR i CI. Ograniczenia kliniczne, sprzętowe i platformowe nadal obowiązują.
