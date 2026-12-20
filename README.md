# The Charter Clearing

A cozy, stylized low-poly woodland village simulator built on **Unreal Engine 5.9.0 (`Win64`)**, featuring a polar-grid settlement, seasonal crop and festival demand cycles, Normal vs. Crunch workforce shifts, and binary village policies.

* **Architecture:** Authoritative deterministic C++ simulation (`UVillageSubsystem`, fixed-point 10 Hz tick) with presentation-only Blueprints, AI, and animations.
* **Specification:** See [`docs/master_implementation_specification.md`](docs/master_implementation_specification.md) for the complete standalone design and technical spec.
* **Economy Validator:** Run `python tools/sim_validator.py` to execute the headless fixed-point economy reference simulation.

---

## Target Environment & Prerequisites

* **OS:** Windows 10/11 64-bit (`Win64`)
* **Engine:** Unreal Engine **5.9.0** (DirectX 12 / SM6)
* **IDE & Toolchain:** Visual Studio 2026 Community (or Visual Studio 2022 v17.14+) with *Game development with C++*
* **Version Control:** Git + **Git LFS** (`git lfs install`)
* **Optional Tooling:** Python 3.10+ (for `tools/sim_validator.py`)

---

## Tentative Repository Structure

```text
CharterClearing/
├── README.md
├── .gitignore
├── .gitattributes
├── CharterClearing.uproject          # Generated when creating the UE 5.9 C++ project
├── Config/                           # UE project config (DefaultEngine.ini, etc.)
├── Content/                          # UE assets tracked via Git LFS
│   ├── Audio/                        # SFX_*, MUS_*, AMB_*
│   ├── Blueprints/                   # BP_VillageGameMode, BP_OrbitCameraPawn, BP_Villager, ...
│   ├── Data/                         # Imported UE DataTables (DT_*)
│   ├── Input/                        # IMC_VillageDefault, IA_*
│   ├── Maps/                         # L_MainMenu, L_Village
│   ├── Materials/                    # MPC_Season, M_*, MI_*
│   ├── Meshes/                       # SM_*, SK_*
│   ├── UI/                           # WBP_MainMenu, WBP_HUD, WBP_Inspector, ...
│   └── VFX/                          # NS_*
├── Source/
│   └── CharterClearing/
│       ├── CharterClearing.Build.cs
│       ├── Public/                   # CharterTypes.h, VillageSubsystem.h, ...
│       └── Private/                  # *.cpp
├── DataSource/                       # Extracted CSV source tables (DT_*.csv)
├── docs/
│   └── The_Charter_Clearing_Master_Implementation_Specification_v2.0.md
└── tools/
    └── sim_validator.py
```

---

## Quick Start

1. **Initialize Git LFS** (once per machine):
   ```powershell
   git lfs install
   ```
2. **Verify the Economy Model (optional, before C++):**
   ```powershell
   python tools/sim_validator.py
   ```
3. **Create the UE 5.9.0 Project:**
   * Open Unreal Engine 5.9.0 → **Games → Blank → C++**.
   * Set the project location to this repo root and name it `CharterClearing`.
   * Enable plugins: `EnhancedInput`, `StateTree`, `GameplayStateTree`, `SmartObjects`, `Niagara`.
4. **Import Datasets:**
   * Import all `DataSource/DT_*.csv` files into `Content/Data/` using the matching C++ `FTableRowBase` structs defined in the Master Spec (Section 7).
5. **Run Automated Tests:**
   * Open **Tools → Test Automation (Session Frontend)** and run `CharterClearing.*`.

---

## 7-Day Sprint Milestones

* **Day 1:** Polar grid generator (3 rings), orbit camera (`-45°`), ghost placement.
* **Day 2:** Authoritative `UVillageSubsystem`, `0x/1x/2x/4x` clock, construction/upgrade/demolish, Market.
* **Day 3:** Worker assignment, production cycles, recipes, upkeep/hunger/mood, presentation-only `BP_Villager`.
* **Day 4:** Policies, Tier 1–4 unlocks, Festival lifecycle, Charter Restoration, Endless/Retry.
* **Day 5:** UMG HUD, Inspector, menus, `UVillageSaveGame` (CRC32 + backup).
* **Day 6:** `MPC_Season` palettes, SFX/VFX, playtest & balance pass.
* **Day 7:** Acceptance test pass, `Win64` Shipping package, offline smoke test, ZIP release.