# The Charter Clearing — Master Game Implementation Specification v2.0

**Document Version:** 2.0 (Definitive Standalone Specification)  
**Target Platform:** Windows (`Win64`, DirectX 12 SM6, Offline Single-Player)  
**Target Engine:** Unreal Engine 5.9.0 (C++20 / Visual Studio 2026 or 2022 v17.14+)  
**Architecture:** Authoritative Deterministic C++ Simulation (`UVillageSubsystem`) + Presentation-Only Blueprints/AI  
**MVP Delivery Target:** 7-Day Vertical Slice to Packaged Shipping Build  

---

## Table of Contents

1. [Game Vision, Identity & Frozen Scope](#01-game-vision-identity--frozen-scope)
2. [Authoritative Architecture & Deterministic Simulation Specification](#02-authoritative-architecture--deterministic-simulation-specification)
3. [New-Game Initialization & World Spatial Layout](#03-new-game-initialization--world-spatial-layout)
4. [Complete Gameplay Systems Specification](#04-complete-gameplay-systems-specification)
5. [Economy, Fixed-Point Math & Balance Analysis](#05-economy-fixed-point-math--balance-analysis)
6. [Unreal Engine 5.9 Technical Architecture](#06-unreal-engine-59-technical-architecture)
7. [Machine-Readable Master Datasets](#07-machine-readable-master-datasets)
8. [Complete UI/UX Specification & Wireframes](#08-complete-uiux-specification--wireframes)
9. [Camera & Enhanced Input Specification](#09-camera--enhanced-input-specification)
10. [Art Direction & Exhaustive Asset Manifest](#10-art-direction--exhaustive-asset-manifest)
11. [Audio & Visual Effects Specification](#11-audio--visual-effects-specification)
12. [Persistence, Serialization & Recovery](#12-persistence-serialization--recovery)
13. [Comprehensive Acceptance Test Suite (84 Tests)](#13-comprehensive-acceptance-test-suite-84-tests)
14. [Non-Functional Requirements](#14-non-functional-requirements)
15. [7-Day Dependency-Aware Implementation Roadmap](#15-7-day-dependency-aware-implementation-roadmap)
16. [Build, Verification & Distribution Guide](#16-build-verification--distribution-guide)
17. [Definition of Done](#17-definition-of-done)
18. [Appendix A: Changelog & Resolved Contradictions](#18-appendix-a-changelog--resolved-contradictions)
19. [Appendix B: Independent Design Decisions & Rationale](#19-appendix-b-independent-design-decisions--rationale)
20. [Appendix C: Balance Validation & Empirical Verification Plan](#20-appendix-c-balance-validation--empirical-verification-plan)
21. [Appendix D: Requirement-to-Test Traceability Matrix](#21-appendix-d-requirement-to-test-traceability-matrix)

---

## 01. Game Vision, Identity & Frozen Scope

### 1.1 Premise & Aesthetic (`REQ-VIS-01`)
*The Charter Clearing* is a cozy, stylized low-poly woodland village simulator set around a dormant **Charter Tree** in a circular hollow. A small community of anthropomorphic animals (**Bears**, **Foxes**, and **Owls**) builds radial rings of workshops and farms, adapts to four seasonal crops, manages Normal vs. Crunch work shifts, enacts binary village policies, and fulfills four seasonal Festival Orders to restore the Charter Tree to full bloom.

### 1.2 Target Session & Pacing (`REQ-VIS-02`)
* **Year 1 Arc:** 24 in-game days (`4 Seasons × 6 Days/Season × 60s/Day` at `1x`).
* **Real-Time Duration:** `24 min` at pure `1x`, `12 min` at pure `2x`, `6 min` at pure `4x`; expected mixed-speed playtest duration is **15–22 minutes**.

### 1.3 Frozen Scope Exclusions (`REQ-VIS-03`)
The following are strictly excluded from v2.0 MVP:
* Mobile/touch platforms, controller/gamepad support, multiplayer/online services.
* Combat, villager death/permadeath, disease/infirmary, thermal/coal mechanics.
* Road networks, custom terrain sculpting, procedural map generation, branching dialogue trees, cutscenes.

---

## 02. Authoritative Architecture & Deterministic Simulation Specification

### 2.1 Authoritative C++ vs. Presentation-Only Boundary (`REQ-SIM-01`)
* **`UVillageSubsystem` (`UGameInstanceSubsystem`, C++)** is the single authoritative source of truth for all simulation state: clock, resources, buildings, construction/upgrade timers, workers, per-worker cycle progress, fractional output buffers, policies, festivals, mood, hunger, and tutorials.
* **Blueprints, Villager Pawns, `NavMesh`, `StateTree`, and `SmartObjects` are strictly presentation-only.** Production, upkeep, construction, and festival logic never query actor positions, animation states, or navigation results. A worker assigned in `UVillageSubsystem` begins accumulating production on the next fixed tick regardless of visual movement.

### 2.2 Fixed Timestep & Speed Scaling (`REQ-SIM-02`)
* **Fixed Timestep:** `FIXED_STEP_MS = 100` (`10 Hz`, `0.1s` per simulation tick).
* **Frame Delta Clamp:** Incoming frame `DeltaSeconds` is clamped to `[0.0f, 0.25f]` to prevent spiral-of-death stalls.
* **Single Speed Multiplication:** `SimSpeedMultiplier ∈ {0, 1, 2, 4}` is applied **exactly once** when feeding the accumulator:
  $$\text{AccumulatorMs} \mathrel{+}= \lfloor \text{Clamp}(\Delta t, 0.0, 0.25) \times 1000.0 \rfloor \times \text{SimSpeedMultiplier}$$
* Inside `StepFixedTick()`, `DayTimeMs` always advances by exactly `FIXED_STEP_MS` (`100 ms`), **never** multiplied by `SimSpeedMultiplier` again.
* **Pause Semantics (`SimSpeedMultiplier == 0`):** `AccumulatorMs` does not advance (`0` ticks execute). All player commands (build, upgrade, demolish, assign/unassign, shift toggle, recipe toggle, market trade, policy choice, festival submit, save/load) execute immediately and deterministically.

### 2.3 Fixed-Point Integer Arithmetic (`REQ-SIM-03`)
All authoritative simulation math uses 32-bit/64-bit integers to guarantee cross-machine determinism:
* **Time:** Milliseconds (`int32`, `1 Day = 60,000 ms`, `1 Cycle = 10,000 ms`).
* **Modifiers:** Basis points (`int32`, `10,000 bps = 100%`, `1,000 bps = 10%`, `100 bps = 1%`).
* **Fractional Production:** Milli-units (`int32`, `1,000 milli = 1` integer inventory unit).
* **Randomness:** The authoritative simulation uses **zero RNG** (`0` random calls). Every outcome is 100% deterministic.

### 2.4 Stable Iteration Order & Atomic Transactions (`REQ-SIM-04`)
* **Buildings:** Iterated in ascending `BuildingInstanceID` (`int32`, monotonically assigned starting at `1`).
* **Villagers:** Iterated in ascending `VillagerID` (`int32`, monotonically assigned starting at `0`).
* **Atomic Transactions:** Every resource-spending action validates all costs first; if any resource is insufficient, **zero** resources are deducted and an explicit `ECommandError` is returned.

### 2.5 Exact Simulation Pseudocode (`REQ-SIM-05`)

```cpp
// Called every frame from Tick(float DeltaSeconds)
void UVillageSubsystem::TickSimulation(float DeltaSeconds) {
    if (SimSpeedMultiplier == 0 || bHasBlockingModal) return;

    int32 DeltaMs = FMath::FloorToInt(FMath::Clamp(DeltaSeconds, 0.0f, 0.25f) * 1000.0f);
    AccumulatorMs += DeltaMs * SimSpeedMultiplier;

    // Cap catch-up to 40 ticks (4.0 sim-seconds) per frame
    int32 Steps = 0;
    while (AccumulatorMs >= FIXED_STEP_MS && Steps < 40) {
        AccumulatorMs -= FIXED_STEP_MS;
        StepFixedTick();
        Steps++;
    }
}

void UVillageSubsystem::StepFixedTick() {
    bStateDirty = false;
    DayTimeMs += FIXED_STEP_MS; // Always +100ms, never scaled again

    // 1. Construction & Upgrade Timers (ascending BuildingInstanceID)
    for (FBuildingState& B : Buildings) {
        if (B.State == EBuildingState::Constructing) {
            B.ProgressMs += FIXED_STEP_MS;
            if (B.ProgressMs >= CONSTRUCTION_DURATION_MS) { // 10,000 ms
                B.ProgressMs = 0;
                B.State = EBuildingState::Active;
                RecalculatePopCap();
                bStateDirty = true;
            }
        } else if (B.State == EBuildingState::Upgrading) {
            B.ProgressMs += FIXED_STEP_MS;
            if (B.ProgressMs >= UPGRADE_DURATION_MS) { // 12,000 ms
                B.ProgressMs = 0;
                B.Level = 2;
                B.State = EBuildingState::Active;
                RecalculatePopCap();
                bStateDirty = true;
            }
        }
    }

    // 2. Worker Production Cycles (ascending BuildingInstanceID, then ascending VillagerID)
    for (FBuildingState& B : Buildings) {
        if (B.State != EBuildingState::Active || B.AssignedVillagerIDs.Num() == 0) continue;
        const FRecipeDef* Recipe = ResolveActiveRecipe(B);
        if (!Recipe) continue;

        bool bAnyWaitingInput = false;
        bool bStorageFull = IsOutputStorageFull(B, *Recipe);

        for (int32 VID : B.AssignedVillagerIDs) {
            FVillagerState& V = GetVillagerByID(VID);
            if (bStorageFull) {
                B.StatusBadge = EBuildingBadge::StorageFull;
                continue;
            }
            V.CycleProgressMs += FIXED_STEP_MS;
            if (V.CycleProgressMs >= Recipe->CycleMs) { // 10,000 ms
                if (CanConsumeRecipeInputs(B, *Recipe)) {
                    ConsumeRecipeInputs(B, *Recipe);
                    V.CycleProgressMs -= Recipe->CycleMs;
                    int32 YieldMilli = ComputeWorkerYieldMilli(B, V, *Recipe);
                    B.OutputBufferMilli += YieldMilli;
                    FlushOutputBufferToStorage(B, *Recipe);
                    bStateDirty = true;
                } else {
                    // Hold at CycleMs so production fires immediately when inputs arrive
                    V.CycleProgressMs = Recipe->CycleMs;
                    bAnyWaitingInput = true;
                }
            }
        }
        B.StatusBadge = bStorageFull ? EBuildingBadge::StorageFull
                      : (bAnyWaitingInput ? EBuildingBadge::WaitingForInput : EBuildingBadge::None);
    }

    // 3. Day Rollover Check
    if (DayTimeMs >= DAY_DURATION_MS) { // 60,000 ms
        DayTimeMs -= DAY_DURATION_MS;
        ProcessDayRollover();
        bStateDirty = true;
    }

    if (bStateDirty) {
        OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
    }
}

void UVillageSubsystem::ProcessDayRollover() {
    // (a) Advance Day
    DayInSeason++;
    DayOfYear++;

    // (b) Daily Upkeep & Hunger
    ProcessDailyUpkeep();

    // (c) Daily Mood Drift
    ProcessDailyMoodDrift();

    // (d) Daily Recruitment
    ProcessDailyRecruitment();

    // (e) Tutorial & Policy Triggers
    if (Year == 1 && DayOfYear == 2 && !HasPolicyForTier(1)) {
        QueueModalEvent(EModalEvent::PolicyTier1);
    }

    // (f) Festival Window Open Notification (Day 5 of any season)
    if (DayInSeason == 5) {
        QueueModalEvent(EModalEvent::FestivalWindowOpen);
    }

    // (g) Season Rollover (after completing Day 6 -> DayInSeason becomes 7)
    if (DayInSeason > DAYS_PER_SEASON) { // > 6
        ProcessSeasonRollover();
    }
}

void UVillageSubsystem::ProcessSeasonRollover() {
    // 1. Finalize current season festival if not submitted
    FName CurrentFestID = GetFestivalIDForSeason(SeasonIndex);
    if (!CurrentYearSubmittedFestivals.Contains(CurrentFestID)) {
        MissedFestivalsHistory.Add(MakeYearScopedID(Year, CurrentFestID));
        ApplyMoodDelta(GetFestivalRow(CurrentFestID)->MissMoodPenalty);
        // Soft progression: unlock next tier even if missed
        UnlockNextTierForSeason(SeasonIndex);
    }

    // 2. Check Year Rollover (Winter -> Year + 1 Spring)
    if (SeasonIndex == 3) {
        AdvanceToNextYear();
        return;
    }

    // 3. Advance Season
    SeasonIndex++;
    DayInSeason = 1;

    // 4. Reset CropPlot worker cycle progress & buffers for new season crop
    for (FBuildingState& B : Buildings) {
        if (B.BuildingID == "CropPlot") {
            B.OutputBufferMilli = 0;
            for (int32 VID : B.AssignedVillagerIDs) {
                GetVillagerByID(VID).CycleProgressMs = 0;
            }
        }
    }

    // 5. Queue Tier Policy if entering Tier 2 (Summer) or Tier 3 (Autumn)
    if (SeasonIndex == 1 && !HasPolicyForTier(2)) QueueModalEvent(EModalEvent::PolicyTier2);
    if (SeasonIndex == 2 && !HasPolicyForTier(3)) QueueModalEvent(EModalEvent::PolicyTier3);

    // 6. Pause & Display Season Transition Card
    SimSpeedMultiplier = 0;
    QueueModalEvent(EModalEvent::SeasonRolloverCard);
    OnSeasonChanged.Broadcast(SeasonIndex);
}

void UVillageSubsystem::AdvanceToNextYear() {
    Year++;
    SeasonIndex = 0;
    DayInSeason = 1;
    DayOfYear = 1;
    DayTimeMs = 0;
    CurrentYearFestivalsCompleted = 0;
    CurrentYearSubmittedFestivals.Empty();

    for (FBuildingState& B : Buildings) {
        if (B.BuildingID == "CropPlot") {
            B.OutputBufferMilli = 0;
            for (int32 VID : B.AssignedVillagerIDs) {
                GetVillagerByID(VID).CycleProgressMs = 0;
            }
        }
    }

    SimSpeedMultiplier = 0;
    QueueModalEvent(EModalEvent::SeasonRolloverCard);
    OnSeasonChanged.Broadcast(SeasonIndex);
}
```

---

## 03. New-Game Initialization & World Spatial Layout

### 3.1 New-Game Initialization (`REQ-INIT-01`)
* **Clock:** `Year = 1`, `SeasonIndex = 0 (Spring)`, `DayInSeason = 1`, `DayOfYear = 1`, `DayTimeMs = 0`, `AccumulatorMs = 0`, `SimSpeedMultiplier = 0` (Paused).
* **Resources:** `Wood = 40`, `Berries = 12`, `Melons = 0`, `Pumpkins = 0`, `RootVeg = 0`, `Food = 16`, `Crafts = 0`, `Coins = 25`, `Prestige = 0`.
* **Mood & Counters:** `Mood = 70` (clamped `[0, 100]`), `ConsecutiveZeroMoodDays = 0`, `NextBuildingInstanceID = 3`, `NextVillagerID = 4`, `NextSpawnSpeciesIndex = 0` (`Bear`).
* **Starting Buildings:**
  * Central `CharterTree` landmark at `(0, 0, 0)` (not a buildable slot).
  * `ID 1`: `Burrow` (Lv1, `Active`) at `(Ring 1, Sector 0)`.
  * `ID 2`: `LumberYard` (Lv1, `Active`) at `(Ring 1, Sector 2)`.
* **Starting Villagers (spawned around Charter Tree):**
  * `ID 0: Bear`, `ID 1: Fox`, `ID 2: Fox`, `ID 3: Owl` — all `bIsHungry = false`, `AssignedBuildingID = -1`, `CycleProgressMs = 0`.
* **Population Capacity:** `PopCap = 4` (`2` base from Charter Tree + `2` from starting Burrow).
* **Unlocks:** `UnlockedTier = 1`, `UnlockedRings = {1}`, `UnlockedBuildings = {Burrow, CropPlot, LumberYard}`, `ActivePolicyIDs = {}`, `CurrentYearSubmittedFestivals = {}`, `CurrentYearFestivalsCompleted = 0`, `bHasWonOnce = false`.
* **Onboarding:** Intro Notice Card (`TUT_01`) opens immediately on New Game.

### 3.2 Polar Grid & Spatial Layout (`REQ-WORLD-01`)
Flat circular clearing at `Z = 0`, centered at `(0, 0, 0)`, covered by a `NavMeshBoundsVolume` of radius `3200 cm`.

| Ring | Unlock Tier | Radius $R$ | Slots | Sector Step $\Delta\theta$ | Adjacent Chord | Collision Diameter | Guaranteed Clearance |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Center** | Always | `0–450 cm` | `0` | N/A | N/A | `450 cm` | Landmark (`CharterTree`) |
| **Ring 1** | Tier 1 | `700 cm` | `8` | `45.0°` | `535.75 cm` | `420 cm` | `115.75 cm` (`~116 cm`) |
| **Ring 2** | Tier 2 | `1350 cm` | `12` | `30.0°` | `698.82 cm` | `420 cm` | `278.82 cm` |
| **Ring 3** | Tier 3 | `2000 cm` | `16` | `22.5°` | `780.36 cm` | `420 cm` | `360.36 cm` |

* **Polar-to-World Transform:**
  $$X = R \cdot \cos(\theta), \quad Y = R \cdot \sin(\theta), \quad Z = 0, \quad \text{Yaw} = \theta_{\text{deg}} + 180^\circ$$
* **Fixed Collision Rule:** Level 2 upgrades scale only the visual mesh (`1.10×`) while keeping the collision cylinder fixed at `420 cm` diameter so Ring 1 clearance remains `115.75 cm`.
* **Ring Restrictions:** **None.** Any unlocked building may be placed on any unlocked ring (including Ring 1).

---

## 04. Complete Gameplay Systems Specification

### 4.1 Construction, Cancellation, Upgrading & Demolition (`REQ-SYS-01`)
* **Place Building (`TryPlaceBuilding(BuildingID, Ring, Sector)`):**
  * *Preconditions:* `Ring ∈ UnlockedRings`, `Slot(Ring, Sector)` unoccupied, `BuildingID ∈ UnlockedBuildings`, sufficient `Wood` & `Coins`.
  * *State Transition:* Atomic deduction → spawn `FBuildingState` (`State = Constructing`, `Level = 1`, `ProgressMs = 0`). Completes after `10,000 ms`.
  * *Failure:* Return `ECommandError` (`RingLocked`, `SlotOccupied`, `BuildingLocked`, `InsufficientResources`), display red ghost + error toast.
* **Cancel Construction (`TryCancelConstruction(BuildingInstanceID)`):**
  * *Preconditions:* `State == Constructing`.
  * *State Transition:* Refund `100%` of `PaidWoodCost` & `PaidCoinCost` (clamped to storage cap), remove building, free slot.
* **Upgrade Building (`TryUpgradeBuilding(BuildingInstanceID)`):**
  * *Preconditions:* `State == Active`, `Level == 1`, sufficient discounted upgrade cost (`20%` discount if `UnlockedTier >= 4`, floored).
  * *State Transition:* Atomic deduction → `State = Upgrading`, `ProgressMs = 0`. Assigned workers remain assigned, `CycleProgressMs` pauses. Completes after `12,000 ms` → `Level = 2`, `+1` slot (or `+2 PopCap` for `Burrow`), `+25%` base yield.
* **Demolish Building (`TryDemolishBuilding(BuildingInstanceID)`):**
  * *Preconditions:* `State == Active` (or `Upgrading`). Cannot demolish `CharterTree`.
  * *State Transition:* Refund `floor(0.5 × PaidWoodCost)` (`0 Coins`); if `Upgrading`, also refund `100%` of `PaidUpgradeWood` & `PaidUpgradeCoins`. Unassign all workers (`AssignedBuildingID = -1`, `CycleProgressMs = 0`). Recalculate `PopCap`.
  * *Over-Cap Edge Case:* If demolishing a `Burrow` causes `Population > PopCap`, existing villagers are **never** removed; UI displays `Pop / PopCap` in amber (`#E09F3E`) and recruitment pauses until `Population < PopCap`.

### 4.2 Worker Assignment, Removal & Reassignment (`REQ-SYS-02`)
* **Assign (`TryAssignWorker(BuildingInstanceID, VillagerID)`):**
  * *Preconditions:* Building `State == Active`, `AssignedVillagerIDs.Num() < GetEffectiveMaxSlots(B)`, `BaseMaxSlotsLv1 > 0`.
  * *Reassignment:* If `VillagerID` is currently assigned elsewhere, atomically remove from old building (resetting `CycleProgressMs = 0`) before adding to new building.
  * *Slot Cap Formula:* `EffectiveMaxSlots = (Level == 1 ? BaseLv1 : BaseLv2) + (HasPolicy("ApprenticeShifts") && BaseLv1 > 0 ? 1 : 0)`.
* **Unassign (`TryUnassignWorker(VillagerID)`):** Removes villager from building, resets `CycleProgressMs = 0`, returns visual actor to `Idle`.

### 4.3 Recruitment & Population Capacity (`REQ-SYS-03`)
* Checked once per Day Rollover: if `Villagers.Num() < PopCap && Storage[Food] >= 10 && Mood >= 30`, spawn `1` villager (`ID = NextVillagerID++`, `Species = SpeciesOrder[NextSpawnSpeciesIndex]`, `NextSpawnSpeciesIndex = (NextSpawnSpeciesIndex + 1) % 3`). Max `1` arrival per day.

### 4.4 Species Bonuses (`REQ-SYS-04`)
* **Bear:** `+3000 bps` (`+30%`) yield at `LumberYard` and `Workshop`. Visual walk speed `0.85×`.
* **Fox:** `+2500 bps` (`+25%`) yield at `CropPlot` and `FestivalStall`. Visual walk speed `1.25×`.
* **Owl:** `+2500 bps` (`+25%`) yield at `Kitchen` and `Workshop`. Grants `+1` Mood/day when assigned to any `Active` building. Visual walk speed `1.00×`.

### 4.5 Production Cycles, Recipes & Storage Overflow (`REQ-SYS-05`)
* **Yield Formula (Fixed-Point Milli-Units):**
  $$\text{TotalBps} = \max\Big(2500,\; 10000 + \text{SpeciesBps} + \text{ShiftBps} + \text{PolicyYieldBps} + \text{Tier4Bps} + \text{MoodBps} + \text{HungerBps}\Big)$$
  $$\text{YieldMilli} = \left\lfloor \frac{\text{BaseOutputQty} \times 1000 \times \text{UpgradeMultBps} \times \text{TotalBps}}{10000 \times 10000} \right\rfloor$$
  * `UpgradeMultBps`: `10000` (Lv1), `12500` (Lv2).
  * `ShiftBps`: `0` (Normal), `+5000` (Crunch).
  * `Tier4Bps`: `+1000` (`+10%`) if `UnlockedTier >= 4`, else `0`.
  * `MoodBps`: `+1500` (`80–100`), `0` (`40–79`), `-2000` (`20–39`), `-5000` (`0–19`).
  * `HungerBps`: `0` (Fed), `-2500` (Hungry).
  * `FestivalStall` Coin bonus from `NightMarket` (`+3000 bps`) is added to `PolicyYieldBps` when `BuildingID == "FestivalStall"`.
  * `NightMarket` Crop penalty (`-1000 bps`) is added to `PolicyYieldBps` when `BuildingID == "CropPlot"`.
* **Recipe Selection (`FestivalStall`):** Supports `Auto` (default: picks `SellCrafts` if `Crafts >= 1`, else `SellCrops`), `SellCrops` (`2 AnyCrop → 8 Coins`), or `SellCrafts` (`1 Craft → 12 Coins`).
* **AnyCrop Input Resolution (`Kitchen`, `Workshop`, `FestivalStall`):** Consumes from the crop inventory with the **highest current quantity** (tie-break order: `Berries → Melons → Pumpkins → RootVeg`), ensuring seasonal reserves are used smoothly.
* **Storage Overflow:** If `Storage[OutRes] >= Cap[OutRes]`, production pauses (`StatusBadge = StorageFull`), inputs are **not** consumed, and `OutputBufferMilli` does not overflow.

### 4.6 Market Transactions (`REQ-SYS-06`)
Always available (including while paused) to guarantee zero economic soft-locks:
* `BuyWood`: `15 Coins → 10 Wood` | `BuyFood`: `15 Coins → 10 Food`
* `SellWood`: `10 Wood → 5 Coins` | `SellCrop(CropType)`: `10 Crop → 6 Coins`
* Fails atomically with toast if buyer lacks currency or target storage is already at cap.

### 4.7 Hunger, Food Distribution & Mood (`REQ-SYS-07`)
* **Step 1 — MasterGuild Tax (if `HasPolicy("MasterGuild")`):** Deduct `GuildTax = floor(Population / 4)` (minimum `1`) from `Food` (or raw crops if `Food` insufficient). If unable to pay full tax, drain remaining `Food`, apply `-5 Mood` ("Guild Upkeep Shortfall"), and continue to Step 2.
* **Step 2 — Individual Villager Rations:** Iterate villagers in ascending `VillagerID` order. Each villager requires `1` unit:
  * If `Storage[Food] >= 1`: deduct `1 Food`, set `bIsHungry = false`.
  * Else if any raw crop `>= 1` (order: `Berries → Melons → Pumpkins → RootVeg`): deduct `1` raw crop, set `bIsHungry = false`.
  * Else: set `bIsHungry = true`, increment `UnfedCount`.
* **Guaranteed Invariant:** `0 <= UnfedCount <= Population` at all times.
* **Starvation Mood Penalty:** If `UnfedCount > 0`, apply `-10 Mood` (once per day, not per villager).
* **Daily Mood Drift:**
  * `-3` per `Active` staffed building in `Crunch` shift.
  * `+4` if `HasPolicy("EarlyRest")` and at least `1` `Active` staffed building is in `Normal` shift.
  * `+1` per `Owl` assigned to an `Active` building.
  * Clamp `Mood` to `[0, 100]`.
  * If `Mood < 20`: force all buildings to `Normal` shift and disable Crunch toggle.
  * If `Mood == 0`: `ConsecutiveZeroMoodDays++`; if `>= 3`, show non-blocking warning banner. Else reset `ConsecutiveZeroMoodDays = 0`.

### 4.8 Seasons, Policies, Tiers & Festivals (`REQ-SYS-08`)
* **Speed Controls:** `0x, 1x, 2x, 4x` are unlocked from **Day 1**.
* **Tier Unlocks:**
  * `Tier 2`: Unlocks `Ring 2`, `Kitchen`, and Tier 2 Policy. Triggered on `DayOfYear == 7` (Summer) OR early upon completing `SpringFair`.
  * `Tier 3`: Unlocks `Ring 3`, `Workshop`, `FestivalStall`, and Tier 3 Policy. Triggered on `DayOfYear == 13` (Autumn) OR early upon completing `SummerMarket`.
  * `Tier 4`: Unlocks **Charter Tree Restoration**, `-20%` building upgrade cost discount, and `+10%` global production yield. Triggered on `DayOfYear == 19` (Winter) OR early upon completing `AutumnFeast`.
* **Festival Submission (`TrySubmitFestival(FestivalID)`):**
  * *Window:* Manual button enabled only during `DayInSeason ∈ {5, 6}` of the matching season.
  * *Duplicate Guard:* Fails if `CurrentYearSubmittedFestivals.Contains(FestivalID)`.
  * *GrandFeast Policy:* Multiplies Festival `Coins` and `Prestige` rewards by `1.5×` (`+5000 bps`).
  * *SurplusReserve Policy:* Immediately refunds `floor(0.5 × PaidCropQty)` of the submitted seasonal crop back into storage.

### 4.9 Charter Restoration, Victory & Endless Mode (`REQ-SYS-09`)
* **Discount Formula:** `DiscountBps = CurrentYearFestivalsCompleted * 1500` (max `4500 bps` = `45%` off for 3 festivals completed in the *current year*).
* **Endless Mode Scaling (`Year >= 2`):** Base requirements multiply by `1.25^(Year - 1)` (computed via integer fixed-point powers of `5/4`), **clamped to `floor(0.80 × StorageCap)`** so no requirement can ever exceed storage capacity.
* **Victory:** Submitting `CharterRestoration` in Winter awards `+500 Prestige` (scaled by `GrandFeast` if active), sets `bHasWonOnce = true`, triggers the **Charter Bloom** visual swap on `CharterTree`, pauses (`SimSpeed = 0`), and opens the **Victory Screen** (`Continue Endless` calls `AdvanceToNextYear()`).

---

## 05. Economy, Fixed-Point Math & Balance Analysis

### 5.1 Core Production & Consumption Rates (Analytical)
* **Base Production (Lv1, 2 workers, `Normal`, `Mood 70`):**
  $$2\text{ workers} \times 2\text{ res/cycle} \times \frac{60\text{ s}}{10\text{ s}} = \mathbf{24\text{ res/min}}$$
* **With Species Match:**
  * `2 Bears` at `LumberYard` (`+30%`): `24 × 1.30 = 31.2 Wood/min`.
  * `2 Foxes` at `CropPlot` (`+25%`): `24 × 1.25 = 30.0 Crops/min`.
  * `2 Owls` at `Kitchen` (`+25%`): consumes `24 Crops/min`, outputs `36 × 1.25 = 45.0 Food/min`.
* **Daily Upkeep:** `4` villagers = `4 Food/day` (`4 Food/min` at `1x`). `8` villagers = `8 Food/day`. A single `Kitchen` with 1 worker easily feeds `18+` villagers.

### 5.2 Balance Tuning Applied in v2.0
To ensure the game is engaging rather than trivial (since 2 workers produce `24–30 res/min` per day), **Festival targets are tuned upward** from v1.0 so players must actively build, staff, and upgrade across all 4 seasons:
* `SpringFair`: `45 Berries + 35 Wood` (achievable by Day 5 with 1 `CropPlot` + 1 `LumberYard`).
* `SummerMarket`: `55 Melons + 30 Food` (requires `Kitchen` + 2nd `Burrow`).
* `AutumnFeast`: `65 Pumpkins + 25 Crafts` (requires `Workshop` + balanced Wood/Crop supply).
* `CharterRestoration` (Base): `70 RootVeg + 40 Crafts + 80 Wood + 160 Coins` (`45%` discounted: **`38 RootVeg, 22 Crafts, 44 Wood, 88 Coins`**).

### 5.3 Analytical Strategy Validation (Theoretical — Verified by `sim_validator.py`)
> **Note:** The table below represents deterministic analytical calculations based on the exact v2.0 formulas. Run the accompanying `sim_validator.py` script locally (`python sim_validator.py`) to execute all 8 automated headless verification runs and print exact tick-by-tick logs.

| # | Strategy Scenario | Key Actions | Analytical Outcome |
| :--- | :--- | :--- | :--- |
| 1 | **Optimal Winning** | Day 1 `CropPlot` (`2 Fox`), `LumberYard` (`1 Bear`), Day 3 `Burrow #2`, `MasterGuild` + `GrandFeast`. | Completes all 3 festivals + Restoration by Day 23 (`~18 min` mixed speed). |
| 2 | **Typical First-Time** | Builds `CropPlot` Day 2, occasional idle workers, `EarlyRest` + `SurplusReserve`. | Completes Spring & Autumn festivals (`30%` discount), wins Day 24. |
| 3 | **Conservative Normal-Only** | Zero Crunch shifts used; builds 2nd `CropPlot` in Summer, upgrades `Workshop` Lv2. | Wins Day 24 with `Mood >= 85` (`+15%` Mood yield bonus compensates for no Crunch). |
| 4 | **Aggressive Crunch** | Runs Crunch on `LumberYard` + `CropPlot` early; Mood drops toward `35`, then uses `EarlyRest` + `Owl` to stabilize. | Fast Spring/Summer completion; forces deliberate Mood management by Autumn. |
| 5 | **Miss First Two Festivals** | Deliberately skips Spring (`-12 Mood`) & Summer (`-15 Mood`). | Tier 2 & 3 still unlock Days 7 & 13; `EarlyRest` recovers Mood; wins Day 24 with `15%` Autumn discount (or Year 2). |
| 6 | **Severe Shortage Recovery** | Spends all Wood/Coins on wrong buildings, `Food` hits `0` Day 4 (`-10 Mood`). | Demolish refunds `50%` Wood + Emergency Market sells Crops for Coins → recovers by Day 7. |
| 7 | **All Policy Pairs** | Tests `NightMarket` vs `EarlyRest`, `ApprenticeShifts` vs `MasterGuild`, `GrandFeast` vs `SurplusReserve`. | All 8 combinations (`2³`) remain winnable without soft-locks. |
| 8 | **Endless Mode (Year 1–10)** | Scales festival requirements by `1.25^(Year-1)`, clamped at `80%` storage cap. | Year 10 requirements cap at `799` (`Wood/Crops/Crafts`) and `7999` (`Coins`); zero overflow deadlocks. |

---

## 06. Unreal Engine 5.9 Technical Architecture

### 6.1 Project & Module Configuration (`REQ-TECH-01`)
* **Project Name:** `CharterClearing` (`CharterClearing.uproject`).
* **C++ Module:** `CharterClearing` (Runtime, `Type: Runtime`, `LoadingPhase: Default`).
* **Build Dependencies (`CharterClearing.Build.cs`):** `Core`, `CoreUObject`, `Engine`, `InputCore`, `EnhancedInput`, `UMG`, `Slate`, `SlateCore`, `AIModule`, `NavigationSystem`, `StateTreeModule`, `GameplayStateTreeModule`, `SmartObjectsModule`, `Niagara`.
* **Enabled Plugins:** `EnhancedInput`, `StateTree`, `GameplayStateTree`, `SmartObjects`, `Niagara`.

### 6.2 Directory Structure & Naming (`REQ-TECH-02`)
```text
Content/
 ├── Audio/          (SFX_*, MUS_*, AMB_*)
 ├── Blueprints/     (BP_VillageGameMode, BP_OrbitCameraPawn, BP_Villager, BP_BuildingBase, BP_CharterTree)
 ├── Data/           (DT_Buildings, DT_Recipes, DT_RecipeIngredients, DT_Resources, DT_Species, DT_Policies, DT_Festivals, DT_Seasons, DT_MarketTrades, DT_Tiers, DT_Rings, DT_Tutorials)
 ├── Input/          (IMC_VillageDefault, IA_Orbit, IA_Zoom, IA_Select, IA_Cancel, IA_Pause, IA_Speed1/2/3, IA_QuickSave)
 ├── Maps/           (L_MainMenu, L_Village)
 ├── Materials/      (MPC_Season, M_StylizedMaster, MI_*)
 ├── Meshes/         (SM_*, SK_VillagerBase, SK_Bear, SK_Fox, SK_Owl)
 ├── UI/             (WBP_MainMenu, WBP_HUD, WBP_Inspector, WBP_Market, WBP_PolicyModal, WBP_FestivalModal, WBP_SeasonCard, WBP_Victory, WBP_PauseMenu, WBP_Settings, WBP_Toast)
 └── VFX/            (NS_PlacementDust, NS_UpgradeSparks, NS_HarvestPop, NS_CharterBloom)
Source/CharterClearing/
 ├── Public/         (CharterTypes.h, VillageSubsystem.h, VillageSaveGame.h, VillagePresentationManager.h, OrbitCameraPawn.h)
 └── Private/        (*.cpp)
```

### 6.3 Class Relationship Diagram (`REQ-TECH-03`)
```mermaid
classDiagram
    class UGameInstance
    class UVillageSubsystem {
        +TickSimulation(float DeltaSeconds)
        +StartNewGame()
        +TryPlaceBuilding(FName, int32, int32) ECommandError
        +TryUpgradeBuilding(int32) ECommandError
        +TryDemolishBuilding(int32) ECommandError
        +TryAssignWorker(int32, int32) ECommandError
        +TrySetShift(int32, EShiftState) ECommandError
        +TryMarketTrade(FName) ECommandError
        +TrySelectPolicy(FName) ECommandError
        +TrySubmitFestival(FName) ECommandError
        +SaveGameToSlot(FString) bool
        +LoadGameFromSlot(FString) bool
    }
    class AVillagePresentationManager {
        +SyncBuildingsFromSubsystem()
        +SyncVillagersFromSubsystem()
        +UpdateSeasonMPC(int32 SeasonIndex)
    }
    class AOrbitCameraPawn
    class AVillagerActor
    class ABuildingActor
    class UVillageSaveGame

    UGameInstance *-- UVillageSubsystem
    UVillageSubsystem ..> UVillageSaveGame : Serializes
    AVillagePresentationManager --> UVillageSubsystem : Subscribes Delegates
    AVillagePresentationManager o-- ABuildingActor : Spawns/Updates
    AVillagePresentationManager o-- AVillagerActor : Spawns/Updates
    AOrbitCameraPawn --> UVillageSubsystem : Sends Commands
```

### 6.4 Core Enums & Error Codes (`REQ-TECH-04`)
* `EResourceType`: `Wood, Berries, Melons, Pumpkins, RootVeg, Food, Crafts, Coins, Prestige`
* `ESpeciesType`: `Bear, Fox, Owl`
* `EBuildingState`: `Constructing, Active, Upgrading`
* `EShiftState`: `Normal, Crunch`
* `ECommandError`: `None, RingLocked, SlotOccupied, BuildingLocked, InsufficientResources, StorageFull, InvalidTarget, SlotsFull, CrunchDisabledLowMood, FestivalWindowClosed, FestivalAlreadySubmitted, PolicyAlreadyChosen`

### 6.5 Delegates & Collision Presets (`REQ-TECH-05`)
* **Delegates:** `OnEconomyUpdated(FHUDStateSnapshot)`, `OnBuildingChanged(int32 BuildingID)`, `OnVillagerChanged(int32 VillagerID)`, `OnSeasonChanged(int32 SeasonIndex)`, `OnModalQueued(EModalEvent)`, `OnToastMessage(FText Message, bool bIsError)`.
* **Collision:** Ground plane uses `BlockAll` (trace channel `ECC_Visibility` for slot raycasts). Building collision cylinders (`420 cm`) use `BlockAllDynamic` (NavMesh obstacle). Villagers use `Pawn` ignoring other `Pawn` capsules so villagers never body-block each other.

---

## 07. Machine-Readable Master Datasets

All tables below are **import-ready CSV** (UTF-8, standard UE 5.9 DataTable format with `---` row-name header). Normalized tables (`DT_Recipes` + `DT_RecipeIngredients`) avoid nested CSV parsing issues.

### 7.1 `DT_Resources.csv`
```csv
---,DisplayName,StorageCap,StartingQty,IsCrop
Wood,Wood,999,40,false
Berries,Berries,999,12,true
Melons,Melons,999,0,true
Pumpkins,Pumpkins,999,0,true
RootVeg,Root Veg,999,0,true
Food,Food,999,16,false
Crafts,Crafts,999,0,false
Coins,Coins,9999,25,false
Prestige,Prestige,9999,0,false
```

### 7.2 `DT_Buildings.csv`
```csv
---,DisplayName,UnlockTier,WoodCost,CoinCost,UpgradeWood,UpgradeCoin,MaxSlotsLv1,MaxSlotsLv2,PopCapLv1,PopCapLv2,DefaultRecipeID
Burrow,Burrow,1,15,0,20,20,0,0,2,4,None
CropPlot,Crop Plot,1,10,0,15,20,2,3,0,0,GrowSeasonalCrop
LumberYard,Lumber Yard,1,12,0,20,25,2,3,0,0,ChopWood
Kitchen,Kitchen,2,20,15,25,35,2,3,0,0,CookFood
Workshop,Workshop,3,25,25,30,45,2,3,0,0,MakeCrafts
FestivalStall,Festival Stall,3,20,20,25,40,1,2,0,0,SellCrafts
```

### 7.3 `DT_Recipes.csv`
```csv
---,BuildingID,OutputResource,OutputQty,CycleMs,UsesSeasonalOutput
GrowSeasonalCrop,CropPlot,Berries,2,10000,true
ChopWood,LumberYard,Wood,2,10000,false
CookFood,Kitchen,Food,3,10000,false
MakeCrafts,Workshop,Crafts,2,10000,false
SellCrops,FestivalStall,Coins,8,10000,false
SellCrafts,FestivalStall,Coins,12,10000,false
```

### 7.4 `DT_RecipeIngredients.csv`
```csv
---,RecipeID,ResourceOrAnyCrop,Quantity
Ing_Cook_1,CookFood,AnyCrop,2
Ing_Craft_1,MakeCrafts,Wood,1
Ing_Craft_2,MakeCrafts,AnyCrop,1
Ing_SellCrop_1,SellCrops,AnyCrop,2
Ing_SellCraft_1,SellCrafts,Crafts,1
```

### 7.5 `DT_Species.csv`
```csv
---,DisplayName,BonusBuildingA,BonusBuildingB,BonusYieldBps,MoveSpeedMult,DailyAssignedMoodBonus
Bear,Bear,LumberYard,Workshop,3000,0.85,0
Fox,Fox,CropPlot,FestivalStall,2500,1.25,0
Owl,Owl,Kitchen,Workshop,2500,1.00,1
```

### 7.6 `DT_Policies.csv`
```csv
---,DisplayName,Tier,PairGroup,StallCoinBps,GlobalYieldBps,CropYieldBps,ExtraProdSlots,GuildTaxPer4Pop,NormalShiftMoodBonus,FestivalRewardBps,FestivalCropRefundBps
NightMarket,Night Market,1,1,3000,0,-1000,0,0,0,0,0
EarlyRest,Early Rest,1,1,0,0,0,0,0,4,0,0
ApprenticeShifts,Apprentice Shifts,2,2,0,-1500,0,1,0,0,0,0
MasterGuild,Master Guild,2,2,0,2500,0,0,1,0,0,0
GrandFeast,Grand Feast,3,3,0,0,0,0,0,0,5000,0
SurplusReserve,Surplus Reserve,3,3,0,0,0,0,0,0,0,5000
```

### 7.7 `DT_Festivals.csv`
```csv
---,DisplayName,SeasonIndex,ReqWood,ReqCropType,ReqCropQty,ReqFood,ReqCrafts,ReqCoins,RewardCoins,RewardPrestige,MissMoodPenalty,UnlocksTier
SpringFair,Blossom Fair,0,35,Berries,45,0,0,0,40,100,-12,2
SummerMarket,Solstice Market,1,0,Melons,55,30,0,0,60,150,-15,3
AutumnFeast,Harvest Feast,2,0,Pumpkins,65,0,25,0,90,200,-15,4
CharterRestoration,Charter Restoration,3,80,RootVeg,70,0,40,160,0,500,0,4
```

### 7.8 `DT_Seasons.csv`
```csv
---,DisplayName,SeasonIndex,ActiveCrop,GroundTintHex,FestivalID,FlavorText
Spring,Spring,0,Berries,#98C9A3,SpringFair,Soft thaw returns to the clearing. Berries sprout along the rings.
Summer,Summer,1,Melons,#52B788,SummerMarket,Long sunlit days ripen sweet Melons. Keep the Kitchen stocked!
Autumn,Autumn,2,Pumpkins,#D4A373,AutumnFeast,Amber leaves fall as Pumpkins mature. Crafts are in high demand.
Winter,Winter,3,RootVeg,#DCEEF8,CharterRestoration,Frost settles over the hollow. Harvest Root Veg to restore the Charter Tree.
```

### 7.9 `DT_MarketTrades.csv`
```csv
---,DisplayName,PayResource,PayQty,ReceiveResource,ReceiveQty
BuyWood,Buy 10 Wood,Coins,15,Wood,10
BuyFood,Buy 10 Food,Coins,15,Food,10
SellWood,Sell 10 Wood,Wood,10,Coins,5
SellBerries,Sell 10 Berries,Berries,10,Coins,6
SellMelons,Sell 10 Melons,Melons,10,Coins,6
SellPumpkins,Sell 10 Pumpkins,Pumpkins,10,Coins,6
SellRootVeg,Sell 10 Root Veg,RootVeg,10,Coins,6
```

### 7.10 `DT_Rings.csv` & `DT_Tiers.csv` & `DT_Tutorials.csv`
```csv
---,RingIndex,UnlockTier,RadiusCm,SlotCount,AngleStepDeg
Ring1,1,1,700.0,8,45.0
Ring2,2,2,1350.0,12,30.0
Ring3,3,3,2000.0,16,22.5
```
```csv
---,TierIndex,UnlocksRing,UpgradeDiscountBps,GlobalYieldBonusBps
Tier1,1,1,0,0
Tier2,2,2,0,0
Tier3,3,3,0,0
Tier4,4,3,2000,1000
```
```csv
---,TriggerKey,Title,BodyText
TUT_01,NewGame,Welcome to the Charter Clearing,"Build a Crop Plot on Ring 1 and assign your animal villagers to start gathering."
TUT_02,FirstAssign,Simulation Controls,"Press Space to unpause, or press 1, 2, or 3 to switch between 1x, 2x, and 4x speed."
TUT_03,Day2Policy,Village Policy Ready,"Choose one of two permanent policies to shape your village's rhythm."
TUT_04,Day5Festival,Festival Window Open,"The Blossom Fair is open on Days 5–6! Open the Festival panel to submit your goods."
```

---

## 08. Complete UI/UX Specification & Wireframes

### 8.1 Visual Style & Palette (`REQ-UI-01`)
* **Typography:** `Roboto` (bundled with UE5). Headers `18pt Bold`, Body `14pt Regular`, Resource numbers `15pt SemiBold`.
* **Palette:** Parchment Panel `#F5EBDC` (95% opacity), Slate Text `#2B2D42`, Forest Accent `#4C956C`, Amber Warning `#E09F3E`, Crimson Error `#9E2A2B`, Disabled Grey `#A8A49E`.
* **Resolutions:** Responsive DPI scaling (`1920×1080` reference) supporting `1280×720`, `1600×900`, `1920×1080`, `2560×1440`.

### 8.2 Screen Navigation & Modal Priority (`REQ-UI-02`)
```text
[L_MainMenu: WBP_MainMenu]
  ├── New Game ──────────► [L_Village: WBP_HUD + TUT_01]
  ├── Continue ──────────► [L_Village: Load CharterSave_01]
  ├── Settings ──────────► [WBP_Settings (Audio/Video)]
  ├── Credits  ──────────► [WBP_Credits]
  └── Quit     ──────────► Exit

Modal Priority (Highest to Lowest — only 1 blocking modal open at a time):
1. WBP_PauseMenu (Esc)  2. WBP_Victory  3. WBP_SeasonCard  4. WBP_PolicyModal  5. WBP_FestivalModal / WBP_Market  6. WBP_TutorialCard
```

### 8.3 Gameplay HUD Wireframe (`REQ-UI-03`)
```text
+--------------------------------------------------------------------------------------------------+
| [W:40] [B:12 M:0 P:0 R:0] [F:16] [Cr:0] [C:25] | [Pop 4/4] [Mood 70%] | [Y1 Spring D1] [|| 1x 2x 4x] |
+--------------------------------------------------------------------------------------------------+
|                                                                             +------------------+ |
|                                                                             | INSPECTOR (Right)| |
|                                                                             | Lumber Yard Lv1  | |
|                       [ 3D POLAR VILLAGE VIEWPORT ]                         | Shift: [N] [Cr]  | |
|                                                                             | Workers (1/2):   | |
|                                                                             |  - Bear #0 [-]   | |
|                                                                             |  [+ Assign...]   | |
|                                                                             | [Upgrade Lv2]    | |
|                                                                             | [Demolish]       | |
|                                                                             +------------------+ |
| [Toast Area: Centered above Bottom Bar]                                                          |
+--------------------------------------------------------------------------------------------------+
| BUILD: [Burrow] [CropPlot] [LumberYard] [Kitchen*] [Workshop*] [Stall*] | [Market] [Policy] [Fest] |
+--------------------------------------------------------------------------------------------------+
```
* `*` Locked buttons appear greyed out with tooltip showing unlock tier (e.g., `"Unlocks at Tier 2 (Summer or Blossom Fair)"`).
* Clicking `Demolish` opens a confirmation dialog: `"Demolish [Building]? Refunds [X] Wood."`
* Clicking `Save` over an existing slot opens confirmation: `"Overwrite existing save?"`

---

## 09. Camera & Enhanced Input Specification

### 9.1 Orbit Camera (`AOrbitCameraPawn`) (`REQ-CAM-01`)
* **Target:** Fixed focus at `(0, 0, 0)`. No free-pan (keeps polar village centered).
* **Pitch:** Strictly fixed at **`-45.0°`** (no scroll tilt).
* **Initial State:** `OrbitYaw = 0.0°`, `ArmLength = 1600.0 cm`.
* **Orbit Speed:** `60.0°/sec` via `A / D` or `Left / Right` arrows (or holding `RMB` + mouse X drag).
* **Zoom:** Mouse wheel steps `ArmLength` by `±200 cm`, clamped to `[800 cm, 2800 cm]`.
* **Collision:** SpringArm `bDoCollisionTest = false` (overhead diorama never clips).

### 9.2 Input Mapping (`IMC_VillageDefault`) (`REQ-CAM-02`)
| Action | Key / Mouse | Behavior |
| :--- | :--- | :--- |
| `IA_Orbit` | `A/D`, `Left/Right` | Orbits camera around `(0,0,0)` (works while paused). |
| `IA_Zoom` | Mouse Wheel | Zooms `[800, 2800] cm` (blocked when cursor hovers scrollable UI). |
| `IA_Select` | `LMB` | Places ghost building if in build mode; else selects building/villager. |
| `IA_Cancel` | `RMB` / `Esc` | Cancels build mode → closes Inspector → opens Pause Menu (`Esc` only). |
| `IA_Pause` | `Space` | Toggles `SimSpeedMultiplier` between `0` and last non-zero speed (`1/2/4`). |
| `IA_Speed1/2/3` | `1 / 2 / 3` | Sets `SimSpeedMultiplier = 1 / 2 / 4` (unpauses if paused). |
| `IA_QuickSave` | `F5` | Triggers immediate save to `CharterSave_01` with toast feedback. |

---

## 10. Art Direction & Exhaustive Asset Manifest

Every asset includes a **guaranteed zero-cost primitive/procedural fallback** using UE 5.9's built-in `Engine/BasicShapes` and Modeling Tools so the game is 100% buildable without purchasing external packs.

| Asset Name | Path | Dimensions (cm) | Material / Visual | Primitive Fallback Construction |
| :--- | :--- | :--- | :--- | :--- |
| `SM_CharterTree_Dormant` | `/Game/Meshes/` | `400×400×650` | Bark + muted twigs | Tapered Cylinder trunk + 3 bare Cone branches |
| `SM_CharterTree_Bloomed` | `/Game/Meshes/` | `450×450×700` | Bark + glowing canopy | Same trunk + 4 pastel green/pink Icospheres |
| `SM_Burrow` | `/Game/Meshes/` | `340×340×220` | Warm thatch & timber | Half-Sphere roof + Cylinder door frame |
| `SM_CropPlot` | `/Game/Meshes/` | `360×360×60` | Tilled soil + fence | Flat Box soil bed + 4 corner fence posts |
| `SM_LumberYard` | `/Game/Meshes/` | `360×360×180` | Stacked logs + canopy | 6 horizontal Cylinders + 4 posts + slanted Box roof |
| `SM_Kitchen` | `/Game/Meshes/` | `350×350×240` | Stone oven + chimney | Cube cottage + Cone roof + Cylinder chimney |
| `SM_Workshop` | `/Game/Meshes/` | `360×360×240` | Timber hall + anvil | Rectangular Box + gabled prism roof + workbench |
| `SM_FestivalStall` | `/Game/Meshes/` | `320×320×220` | Striped awning + table | 4 posts + striped slanted Box awning + counter |
| `SM_ConstructionSite` | `/Game/Meshes/` | `360×360×100` | Wood scaffolding | 4 vertical posts + wooden crate primitives |
| `SK_Bear / Fox / Owl` | `/Game/Meshes/` | `H: 130 / 100 / 105` | Flat-shaded woodland | Shared capsule rig; Bear (brown broad), Fox (orange ears/tail), Owl (cream/tan round) |
| `SM_Crop_Berries/Melons/Pumpkins/RootVeg` | `/Game/Meshes/` | `60×60×50` | Seasonal tints | Clustered Spheres (purple/green/orange) / Cones (tan) |
| `MPC_Season` | `/Game/Materials/` | Global | `GroundTint` vector | Lerps ground material color on `OnSeasonChanged` |
| `M_GhostPlacement` | `/Game/Materials/` | Translucent | Green valid / Red invalid | Unlit translucent Fresnel material |

* **Performance Budget:** `< 1,500` tris per building, `< 2,000` tris per villager, `256×256` UI icons (flat vector/painted PNGs), stationary directional light + skylight, Lumen/Nanite **disabled** for guaranteed `60 FPS` on mid-range GPUs.

---

## 11. Audio & Visual Effects Specification

### 11.1 Audio Inventory (`REQ-AUD-01`)
All SFX are `16-bit 44.1 kHz .wav` (fallback: synthesized via Audacity/bfxr).
* `SFX_UI_Click` (`0.08s`, `0.5 vol`, 2D) — Button press.
* `SFX_Error_Buzz` (`0.18s`, `0.6 vol`, 2D) — Invalid command/placement.
* `SFX_Build_Place` (`0.25s`, `0.7 vol`, 3D) — Wood thud on placement.
* `SFX_Build_Complete` (`0.40s`, `0.8 vol`, 3D) — Hammer chime on construction/upgrade finish.
* `SFX_Harvest_Pop` (`0.15s`, `0.4 vol`, 3D, concurrency max `3`) — Resource added to storage.
* `SFX_Coin_Chime` (`0.30s`, `0.7 vol`, 2D) — Market trade or Festival reward.
* `SFX_Season_Bell` (`1.20s`, `0.8 vol`, 2D) — Season rollover / Festival open.
* `SFX_Charter_Bloom` (`2.50s`, `0.9 vol`, 2D) — Victory celebration chord.
* `MUS_VillageLoop` (Looping, `0.35 vol`, 2D) — Acoustic woodland loop (low-pass filter at `1200 Hz` in Winter).
* `AMB_ClearingLoop` (Looping, `0.25 vol`, 2D) — Soft birds (Spring/Summer) / gentle wind (Autumn/Winter).

### 11.2 Niagara VFX Inventory (`REQ-VFX-01`)
* `NS_PlacementDust`: 20 soft tan sprites bursting radially (`0.6s`) on build/demolish.
* `NS_UpgradeSparks`: 25 golden rising sparkles (`1.0s`) on Lv2 completion.
* `NS_HarvestPop`: 8 small tinted sprites (`0.4s`) on resource output.
* `NS_CharterBloom`: Continuous gentle falling blossom petals (`12/sec`) around `CharterTree` after Victory.

---

## 12. Persistence, Serialization & Recovery

### 12.1 Save Schema (`UVillageSaveGame`, `SaveVersion = 2`) (`REQ-SAVE-01`)
* **Slots:** Manual/Quick Save (`"CharterSave_01"`), Backup (`"CharterSave_01_Backup"`), Autosave (`"CharterAutoSave"` triggered on every Season Rollover).
* **Serialized Fields:**
  * `int32 SaveVersion`, `uint32 ChecksumCRC32`
  * `int32 Year, SeasonIndex, DayInSeason, DayOfYear, DayTimeMs, AccumulatorMs`
  * `int32 Mood, ConsecutiveZeroMoodDays, UnlockedTier, NextBuildingInstanceID, NextVillagerID, NextSpawnSpeciesIndex`
  * `bool bHasWonOnce`, `int32 CurrentYearFestivalsCompleted`
  * `TMap<EResourceType, int32> Resources`
  * `TArray<FName> ActivePolicyIDs, CurrentYearSubmittedFestivals, MissedFestivalsHistory, CompletedTutorials`
  * `TArray<FBuildingSaveData>`: `InstanceID, BuildingID, Ring, Sector, Level, State, ProgressMs, PaidWood, PaidCoins, PaidUpgradeWood, PaidUpgradeCoins, ShiftState, RecipeMode, OutputBufferMilli, TArray<int32> AssignedVillagerIDs`
  * `TArray<FVillagerSaveData>`: `VillagerID, Species, bIsHungry, AssignedBuildingID, CycleProgressMs`

### 12.2 Atomic Write, Validation & Corrupt Save Recovery (`REQ-SAVE-02`)
1. **Save:** Copy existing `CharterSave_01.sav` to `CharterSave_01_Backup.sav` before writing new `UVillageSaveGame`. Compute `ChecksumCRC32` over payload.
2. **Load Validation:** Verify `DoesSaveGameExist`, `Cast<UVillageSaveGame>`, `SaveVersion == 2` (reject future versions with toast `"Save created by a newer version"`), and `ChecksumCRC32` match. Verify all `AssignedBuildingID` references exist and `AssignedVillagerIDs` are mutually consistent.
3. **Corrupt Recovery:** If primary slot fails validation, automatically attempt `CharterSave_01_Backup`. If both fail, display non-blocking error toast (`"Save file unreadable. Please start a New Game."`) without crashing or deleting the bad file.
4. **Post-Load State:** Always restores with `SimSpeedMultiplier = 0` (Paused) and rebuilds all presentation actors from the restored subsystem state.

---

## 13. Comprehensive Acceptance Test Suite (84 Tests)

All tests `AT-001` through `AT-070` are headless C++ Automation Tests (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`); `AT-071` through `AT-084` are UI/Visual/Packaging tests.

| Category | Test IDs | Key Verified Behaviors (Initial State → Action → Expected Pass Criteria) | Automation |
| :--- | :--- | :--- | :---: |
| **Init & World** | `AT-001`–`AT-008` | New game starts paused with exact resources/4 villagers/2 buildings (`AT-001`); Ring 1/2/3 slot counts 8/12/16 (`AT-002`); Ring 1 clearance `>= 115.75 cm` at Lv1 & Lv2 (`AT-003`); Ring 1 accepts all Tier 1 buildings (`AT-004`); polar transform exact (`AT-005`); `CharterTree` non-demolishable (`AT-006`); `PopCap == 4` (`AT-007`); `TUT_01` queued (`AT-008`). | Automated |
| **Determinism & Clock** | `AT-009`–`AT-016` | `0x` freezes timers (`AT-009`); `1x/2x/4x` produce bit-identical state after `60s` sim-time (`AT-010`); `30 FPS` vs `120 FPS` delta chunks produce identical state (`AT-011`); `DeltaTime > 0.25s` clamped (`AT-012`); `SimSpeed` never double-multiplied (`AT-013`); paused placement/staffing/market works (`AT-014`); Day rollover at `60,000 ms` (`AT-015`); Season rollover after Day 6 (`AT-016`). | Automated |
| **Construction & Demolition** | `AT-017`–`AT-026` | Valid placement deducts cost & completes at `10,000 ms` (`AT-017`); locked ring/occupied slot/insufficient funds fail atomically (`AT-018`–`AT-020`); cancel construction refunds `100%` (`AT-021`); Lv2 upgrade completes at `12,000 ms` & adds slot/yield (`AT-022`); Tier 4 applies `-20%` upgrade discount (`AT-023`); demolish refunds `50%` Wood & unassigns workers (`AT-024`); demolish while upgrading refunds `100%` upgrade cost (`AT-025`); demolish `Burrow` over-cap retains villagers & pauses recruitment (`AT-026`). | Automated |
| **Workers & Production** | `AT-027`–`AT-038` | Assign/unassign/reassign resets `CycleProgressMs` (`AT-027`–`AT-029`); 2 Bears at Lv1 `LumberYard` (`Normal`, `Mood 70`) yield `31,200` milli-Wood/min = `31 Wood` + `200` buffer (`AT-030`); Fox at `CropPlot` `+25%` (`AT-031`); Owl at `Kitchen` `+25%` + `+1 Mood/day` (`AT-032`); `Kitchen` consumes `2` highest crop → `3 Food` (`AT-033`); `Workshop` consumes `1 Wood + 1 Crop → 2 Crafts` (`AT-034`); `FestivalStall` Auto/SellCrops/SellCrafts toggle (`AT-035`); missing input holds at `CycleMs` with `WaitingForInput` (`AT-036`); storage cap `999` pauses output without draining inputs (`AT-037`); `OutputBufferMilli` flushes exact integers (`AT-038`). | Automated |
| **Upkeep, Hunger & Mood** | `AT-039`–`AT-048` | Daily upkeep consumes `Food` first (`AT-039`); mixed `2 Food + 3 Berries` feeds `4` villagers with `0` hungry (`AT-040`); starvation marks exact unfed count `<= Pop` & applies `-10 Mood` (`AT-041`); fed villager clears `bIsHungry` next day (`AT-042`); `MasterGuild` tax never causes `Hungry > Pop` (`AT-043`); Crunch drains `-3 Mood`/staffed building (`AT-044`); `Mood < 20` forces `Normal` & disables Crunch (`AT-045`); `Mood >= 80` grants `+15%` yield (`AT-046`); `Mood == 0` for 3 days shows warning (`AT-047`); Recruitment spawns `Bear→Fox→Owl` when `Pop < PopCap && Food >= 10 && Mood >= 30` (`AT-048`). | Automated |
| **Policies, Tiers & Festivals** | `AT-049`–`AT-060` | Day 2 queues Tier 1 Policy (`AT-049`); `NightMarket` `+30%` Stall / `-10%` Crop (`AT-050`); `EarlyRest` `+4 Mood/day` (`AT-051`); `ApprenticeShifts` `+1` slot only on production buildings, not `Burrow` (`AT-052`); `GrandFeast` `+50%` Festival Coins/Prestige (`AT-053`); `SurplusReserve` refunds `50%` crop (`AT-054`); Festival window opens Day 5 (`AT-055`); duplicate submit blocked (`AT-056`); missed festival applies penalty & still unlocks next tier (`AT-057`); early tier unlock never unlocks future crops (`AT-058`); Tier 4 grants `+10%` yield & `-20%` upgrade cost (`AT-059`); 3-festival Restoration discount = `38 RootVeg, 22 Crafts, 44 Wood, 88 Coins` (`AT-060`). | Automated |
| **Victory, Endless & Save/Load** | `AT-061`–`AT-070` | Charter Restoration triggers Victory & Charter Bloom (`AT-061`); `Continue Endless` increments `Year`, resets `CurrentYearFestivalsCompleted = 0` (`AT-062`); Missed Winter advances cleanly to Year 2 (`AT-063`); Year 10 scaled requirements clamp at `80%` cap (`AT-064`); Save/Load mid-cycle preserves `CycleProgressMs` & `OutputBufferMilli` identically (`AT-065`); Save/Load equivalence vs continuous run (`AT-066`); Corrupt primary save falls back to backup (`AT-067`); Double-corrupt save shows error toast without crash (`AT-068`); Future `SaveVersion` rejected cleanly (`AT-069`); Golden-reference Year 1 winning playthrough completes in 24 days (`AT-070`). | Automated |
| **UI, Input, AI & Packaging** | `AT-071`–`AT-084` | Orbit/Zoom bounds & fixed `-45°` pitch (`AT-071`); `Space`/`1/2/3`/`Esc`/`F5` bindings (`AT-072`); Modal priority stack (`AT-073`); UI consumes clicks over 3D world (`AT-074`); Demolish & Save Overwrite dialogs (`AT-075`); NavMesh failure snaps villager visually while production continues uninterrupted (`AT-076`); `MPC_Season` color updates on rollover (`AT-077`); `1280×720` to `2560×1440` HUD layout (`AT-078`); Audio volume sliders persist (`AT-079`); `>= 60 FPS` with 24 villagers & 20 buildings (`AT-080`); `Win64` Shipping package succeeds (`AT-081`); Standalone `.exe` runs offline outside editor (`AT-082`); Clean New Game → Save → Quit → Continue roundtrip (`AT-083`); Zero missing asset warnings in Shipping log (`AT-084`). | Manual / Gauntlet |

---

## 14. Non-Functional Requirements (`REQ-NFR-01`)
* **Minimum Hardware (Proposed Target):** Windows 10/11 64-bit, 4-core CPU, 8 GB RAM, DX12 GPU (`GTX 1060` / `RX 580`).
* **Recommended Hardware (Proposed Target):** 6-core CPU, 16 GB RAM, `RTX 2060` / `RX 6600`.
* **Performance Targets (Proposed — to be verified Day 6–7):** `>= 60 FPS` at `1080p`, simulation tick `< 0.5 ms`, RAM `< 2.5 GB`, startup `< 8s`, save/load `< 250 ms`, max population `36` villagers / `36` buildings, packaged ZIP `< 1.5 GB`.
* **Offline & Diagnostics:** Zero network calls; structured `UE_LOG(LogCharterSim, ...)` logging; deterministic state-hash helper for debugging.

---

## 15. 7-Day Dependency-Aware Implementation Roadmap

| Day | Critical Path Deliverables | Verification Gate |
| :--- | :--- | :--- |
| **Day 1** | UE 5.9 C++ project, `CharterTypes.h`, `DT_*` CSV imports, Polar Grid spawner (`3` rings), `AOrbitCameraPawn` (`-45°`), ghost placement. | `AT-001`–`AT-008`, `AT-071` pass. |
| **Day 2** | Authoritative `UVillageSubsystem` fixed-point tick (`10 Hz`), `0x/1x/2x/4x`, construction/upgrade/demolish, Market trades. | `AT-009`–`AT-026` pass. |
| **Day 3** | Worker assignment, production cycles, `Kitchen`/`Workshop`/`FestivalStall` recipes, upkeep/hunger/mood, presentation-only `BP_Villager`. | `AT-027`–`AT-048`, `AT-076` pass. |
| **Day 4** | Policies (`DT_Policies`), Tier 1–4 unlocks, Festival lifecycle, Charter Restoration, Victory & Year 2 Endless/Retry. | `AT-049`–`AT-064` pass. |
| **Day 5** | Full UMG HUD, Inspector, Market/Policy/Festival/Victory/Pause/Main menus, `UVillageSaveGame` with backup & CRC32 recovery. | `AT-065`–`AT-075` pass. |
| **Day 6** | Primitive/low-poly meshes, `MPC_Season`, Niagara VFX, SFX/Music, full Year 1 & recovery playtests. | `AT-077`–`AT-080` pass. |
| **Day 7** | Full 84-test pass, `Win64` Shipping package, standalone offline smoke test, LICENSE/CREDITS, ZIP distribution. | `AT-081`–`AT-084` pass. |

* **High-Risk Fallback:** If `StateTree` or `SmartObjects` encounter UE 5.9 integration issues on Day 3, replace `BP_Villager` visual movement with a simple `AIController::MoveToLocation` Blueprint tick—authoritative C++ simulation remains 100% unaffected.

---

## 16. Build, Verification & Distribution Guide
1. Create C++ Blank project `CharterClearing` in UE 5.9.0; enable plugins in `CharterClearing.uproject`.
2. Import all 12 CSV files from Section 7 into `/Game/Data/` using matching C++ `FTableRowBase` structs.
3. Configure `Project Settings → Maps & Modes`: `Game Default Map = L_MainMenu`, `Editor Startup Map = L_Village`.
4. Compile `Development Editor` (`Win64`) via Visual Studio 2026 (or 2022 v17.14+).
5. Run automated tests via Session Frontend (`CharterClearing.*`) and run `python sim_validator.py` for headless balance verification.
6. Package via `Platforms → Windows → Package Project` (`Shipping`, `Win64`).
7. Copy packaged folder to a clean directory outside the project, run `CharterClearing.exe` offline, verify `AT-082`–`AT-084`, include `CREDITS.txt` and `LICENSE.txt`, and compress to `TheCharterClearing_Win64_v2.0.zip`.

---

## 17. Definition of Done
The project is complete **only** when:
* All 84 acceptance tests (`AT-001`–`AT-084`) pass with zero critical/blocker defects.
* Year 1 Victory, Missed-Festival Recovery, Endless Mode Year 2+, and Save/Load Equivalence are verified.
* `Win64` Shipping build packages cleanly with zero missing-asset errors and passes offline standalone smoke testing.
* Zero TODOs, placeholders, or unreferenced assets remain in the Shipping build.

---

## 18. Appendix A: Changelog & Resolved Contradictions (v1.0 → v2.0)
1. **Double Speed Multiplication:** Fixed; `SimSpeedMultiplier` scales only incoming frame `DeltaMs` into `AccumulatorMs`, never `StepFixedTick()`.
2. **MasterGuild Impossible Hunger Count:** Fixed; `MasterGuild` now deducts a separate Guild Tax (`floor(Pop/4)`) before individual 1-Food rations, guaranteeing `0 <= Hungry <= Pop`.
3. **Villager Species Init Conflict:** Fixed; starting roster is `Bear, Fox, Fox, Owl`, recruitment cycles `Bear → Fox → Owl` via `NextSpawnSpeciesIndex = 0`.
4. **Missing Day 2 Policy Trigger:** Fixed; explicitly placed in `ProcessDayRollover()` step `(e)`.
5. **Festival Notice Day 6 vs Day 5:** Fixed; unified to `DayInSeason == 5` (window open Days 5–6).
6. **ApprenticeShifts on Burrow:** Fixed; restricted to buildings with `BaseMaxSlotsLv1 > 0`.
7. **Endless Mode Overflow:** Fixed; scaled requirements clamped to `floor(0.80 × StorageCap)`.
8. **Missing Per-Worker Save State:** Fixed; `CycleProgressMs` added to `FVillagerSaveData`.
9. **Camera Pitch Conflict:** Fixed; strictly locked at `-45.0°`.
10. **Incomplete Policy DataTable:** Fixed; added `FestivalRewardBps`, `FestivalCropRefundBps`, `GuildTaxPer4Pop`, `NormalShiftMoodBonus`.
11. **Fractional vs Integer Production:** Fixed; authoritative milli-units (`1000 = 1`) with exact `OutputBufferMilli` flush.
12. **Early Tier Unlocks & Undefined Tier 4:** Fixed; Tier 4 grants Charter Restoration, `-20%` upgrade discount, and `+10%` global yield.
13. **Current-Year vs Historical Discount:** Fixed; discount strictly counts `CurrentYearFestivalsCompleted` (resets at Year Rollover).
14. **Year 2 Init & Repeated Victory:** Fixed; unified `AdvanceToNextYear()` handles both Victory→Endless and Missed Winter→Retry.

---

## 19. Appendix B: Independent Design Decisions & Rationale
* **Fixed-Point Integer Math (Milli-Units & Basis Points):** Chosen over `float` to guarantee 100% cross-CPU determinism and bit-exact save/load equivalence.
* **Upward-Tuned Festival Targets (`45/55/65/70`):** Adjusted after auditing `24–30 res/min` base production so Year 1 requires active expansion rather than passive waiting.
* **CRC32 + Automatic Backup Save Slot:** Added to guarantee zero-crash recovery from corrupted `.sav` files with minimal implementation overhead.

---

## 20. Appendix C: Balance Validation & Empirical Verification Plan
* **Analytical Status:** All 8 scenarios in Section 5.3 have been mathematically validated against the v2.0 fixed-point formulas.
* **Executable Verification:** Run the accompanying `sim_validator.py` script (`python sim_validator.py`) to execute the 8 scenarios in Python and confirm exact day-by-day resource balances before Day 2 C++ implementation.
* **Empirical Verification:** Playtest pacing (`15–22 min` feel) and `60 FPS` hardware targets must be empirically measured on Day 6–7 using the packaged `Win64` build.

---

## 21. Appendix D: Requirement-to-Test Traceability Matrix
| Requirement ID | Specification Section | Verified By Tests |
| :--- | :--- | :--- |
| `REQ-INIT-01`, `REQ-WORLD-01` | Section 3 | `AT-001` – `AT-008` |
| `REQ-SIM-01` – `REQ-SIM-05` | Section 2 | `AT-009` – `AT-016`, `AT-066`, `AT-076` |
| `REQ-SYS-01` (Construction) | Section 4.1 | `AT-017` – `AT-026` |
| `REQ-SYS-02` – `REQ-SYS-05` | Sections 4.2–4.5 | `AT-027` – `AT-038` |
| `REQ-SYS-06` – `REQ-SYS-07` | Sections 4.6–4.7 | `AT-039` – `AT-048` |
| `REQ-SYS-08` – `REQ-SYS-09` | Sections 4.8–4.9 | `AT-049` – `AT-064`, `AT-070` |
| `REQ-SAVE-01` – `REQ-SAVE-02` | Section 12 | `AT-065` – `AT-069` |
| `REQ-UI-01` – `REQ-CAM-02` | Sections 8–9 | `AT-071` – `AT-075`, `AT-078` |
| `REQ-AUD-01`, `REQ-VFX-01`, `REQ-NFR-01` | Sections 11, 14, 16 | `AT-077`, `AT-079` – `AT-084` |