"""
The Charter Clearing v2.0 — Deterministic Headless Economy Validator
Run locally: python sim_validator.py
Mirrors the exact fixed-point integer math (100ms ticks, bps, milli-units)
defined in The_Charter_Clearing_Master_Implementation_Specification_v2.0.md.
"""
from dataclasses import dataclass, field
from typing import Dict, List, Optional

FIXED_STEP_MS = 100
DAY_MS = 60_000
DAYS_PER_SEASON = 6
CYCLE_MS = 10_000
SEASON_CROPS = ["Berries", "Melons", "Pumpkins", "RootVeg"]
CAPS = {
    "Wood": 999, "Berries": 999, "Melons": 999, "Pumpkins": 999,
    "RootVeg": 999, "Food": 999, "Crafts": 999, "Coins": 9999, "Prestige": 9999
}

@dataclass
class Villager:
    vid: int
    species: str
    hungry: bool = False
    building_id: int = -1
    cycle_ms: int = 0

@dataclass
class Building:
    bid: int
    btype: str
    level: int = 1
    shift: str = "Normal"
    output_buffer_milli: int = 0
    workers: List[int] = field(default_factory=list)

class VillageSim:
    def __init__(self):
        self.year = 1
        self.season = 0
        self.day_in_season = 1
        self.day_of_year = 1
        self.day_time_ms = 0
        self.mood = 70
        self.unlocked_tier = 1
        self.res: Dict[str, int] = {
            "Wood": 40, "Berries": 12, "Melons": 0, "Pumpkins": 0,
            "RootVeg": 0, "Food": 16, "Crafts": 0, "Coins": 25, "Prestige": 0
        }
        self.buildings: List[Building] = [
            Building(1, "Burrow"),
            Building(2, "LumberYard"),
        ]
        self.villagers: List[Villager] = [
            Villager(0, "Bear"), Villager(1, "Fox"),
            Villager(2, "Fox"), Villager(3, "Owl"),
        ]
        self.next_bid = 3
        self.next_vid = 4
        self.next_species_idx = 0
        self.policies: List[str] = []
        self.year_festivals_done = 0
        self.submitted_this_year: set = set()
        self.won = False

    def pop_cap(self) -> int:
        return 2 + sum(2 if b.level == 1 else 4 for b in self.buildings if b.btype == "Burrow")

    def add_building(self, btype: str, wood_cost: int, coin_cost: int = 0) -> Optional[int]:
        if self.res["Wood"] < wood_cost or self.res["Coins"] < coin_cost:
            return None
        self.res["Wood"] -= wood_cost
        self.res["Coins"] -= coin_cost
        b = Building(self.next_bid, btype)
        self.next_bid += 1
        self.buildings.append(b)
        return b.bid

    def assign(self, bid: int, vid: int):
        v = next(x for x in self.villagers if x.vid == vid)
        if v.building_id != -1:
            old = next(x for x in self.buildings if x.bid == v.building_id)
            old.workers.remove(vid)
        v.building_id = bid
        v.cycle_ms = 0
        b = next(x for x in self.buildings if x.bid == bid)
        b.workers.append(vid)

    def highest_crop(self) -> Optional[str]:
        best = max(SEASON_CROPS, key=lambda c: self.res[c])
        return best if self.res[best] > 0 else None

    def mood_bps(self) -> int:
        if self.mood >= 80: return 1500
        if self.mood >= 40: return 0
        if self.mood >= 20: return -2000
        return -5000

    def step_tick(self):
        self.day_time_ms += FIXED_STEP_MS
        for b in self.buildings:
            if not b.workers:
                continue
            out_res, base_qty = self._recipe_out(b)
            if self.res[out_res] >= CAPS[out_res]:
                continue
            for vid in b.workers:
                v = next(x for x in self.villagers if x.vid == vid)
                v.cycle_ms += FIXED_STEP_MS
                if v.cycle_ms >= CYCLE_MS and self._consume_inputs(b):
                    v.cycle_ms -= CYCLE_MS
                    yield_milli = self._yield_milli(b, v, base_qty)
                    b.output_buffer_milli += yield_milli
                    whole = b.output_buffer_milli // 1000
                    b.output_buffer_milli %= 1000
                    self.res[out_res] = min(CAPS[out_res], self.res[out_res] + whole)

        if self.day_time_ms >= DAY_MS:
            self.day_time_ms -= DAY_MS
            self._day_rollover()

    def _recipe_out(self, b: Building):
        if b.btype == "CropPlot": return SEASON_CROPS[self.season], 2
        if b.btype == "LumberYard": return "Wood", 2
        if b.btype == "Kitchen": return "Food", 3
        if b.btype == "Workshop": return "Crafts", 2
        if b.btype == "FestivalStall":
            return ("Coins", 12) if self.res["Crafts"] >= 1 else ("Coins", 8)
        return "Wood", 0

    def _consume_inputs(self, b: Building) -> bool:
        if b.btype in ("CropPlot", "LumberYard"):
            return True
        if b.btype == "Kitchen":
            c = self.highest_crop()
            if c and self.res[c] >= 2:
                self.res[c] -= 2
                return True
            return False
        if b.btype == "Workshop":
            c = self.highest_crop()
            if self.res["Wood"] >= 1 and c and self.res[c] >= 1:
                self.res["Wood"] -= 1
                self.res[c] -= 1
                return True
            return False
        if b.btype == "FestivalStall":
            if self.res["Crafts"] >= 1:
                self.res["Crafts"] -= 1
                return True
            c = self.highest_crop()
            if c and self.res[c] >= 2:
                self.res[c] -= 2
                return True
            return False
        return False

    def _yield_milli(self, b: Building, v: Villager, base_qty: int) -> int:
        up_bps = 12500 if b.level == 2 else 10000
        sp_bps = 0
        if v.species == "Bear" and b.btype in ("LumberYard", "Workshop"): sp_bps = 3000
        if v.species == "Fox" and b.btype in ("CropPlot", "FestivalStall"): sp_bps = 2500
        if v.species == "Owl" and b.btype in ("Kitchen", "Workshop"): sp_bps = 2500
        sh_bps = 5000 if b.shift == "Crunch" else 0
        pol_bps = 0
        if "NightMarket" in self.policies:
            if b.btype == "FestivalStall": pol_bps += 3000
            if b.btype == "CropPlot": pol_bps -= 1000
        if "ApprenticeShifts" in self.policies: pol_bps -= 1500
        if "MasterGuild" in self.policies: pol_bps += 2500
        t4_bps = 1000 if self.unlocked_tier >= 4 else 0
        h_bps = -2500 if v.hungry else 0
        total_bps = max(2500, 10000 + sp_bps + sh_bps + pol_bps + t4_bps + self.mood_bps() + h_bps)
        return (base_qty * 1000 * up_bps * total_bps) // (10000 * 10000)

    def _day_rollover(self):
        self.day_in_season += 1
        self.day_of_year += 1
        # Upkeep
        unfed = 0
        for v in self.villagers:
            if self.res["Food"] >= 1:
                self.res["Food"] -= 1
                v.hungry = False
            else:
                c = next((x for x in SEASON_CROPS if self.res[x] >= 1), None)
                if c:
                    self.res[c] -= 1
                    v.hungry = False
                else:
                    v.hungry = True
                    unfed += 1
        if unfed > 0:
            self.mood = max(0, self.mood - 10)
        # Mood drift
        crunch_cnt = sum(1 for b in self.buildings if b.workers and b.shift == "Crunch")
        self.mood -= 3 * crunch_cnt
        if "EarlyRest" in self.policies and any(b.workers and b.shift == "Normal" for b in self.buildings):
            self.mood += 4
        self.mood += sum(1 for v in self.villagers if v.species == "Owl" and v.building_id != -1)
        self.mood = max(0, min(100, self.mood))
        # Recruitment
        if len(self.villagers) < self.pop_cap() and self.res["Food"] >= 10 and self.mood >= 30:
            sp = ["Bear", "Fox", "Owl"][self.next_species_idx]
            self.next_species_idx = (self.next_species_idx + 1) % 3
            self.villagers.append(Villager(self.next_vid, sp))
            self.next_vid += 1
        # Season rollover
        if self.day_in_season > DAYS_PER_SEASON:
            self.day_in_season = 1
            if self.season < 3:
                self.season += 1
                self.unlocked_tier = max(self.unlocked_tier, self.season + 1)
            else:
                self.year += 1
                self.season = 0
                self.day_of_year = 1
                self.year_festivals_done = 0
                self.submitted_this_year.clear()

    def run_days(self, days: int):
        for _ in range(days * (DAY_MS // FIXED_STEP_MS)):
            self.step_tick()

def test_optimal_spring():
    sim = VillageSim()
    cp = sim.add_building("CropPlot", 10)
    sim.assign(2, 0)   # Bear -> LumberYard
    sim.assign(cp, 1)  # Fox -> CropPlot
    sim.assign(cp, 2)  # Fox -> CropPlot
    sim.run_days(4)
    assert sim.res["Berries"] >= 45 and sim.res["Wood"] >= 35, f"Spring check failed: {sim.res}"
    print(f"[PASS] Optimal Spring Day 5 ready: Wood={sim.res['Wood']}, Berries={sim.res['Berries']}, Mood={sim.mood}")

if __name__ == "__main__":
    test_optimal_spring()
    print("Reference simulator ready. Extend with additional strategy functions as needed.")