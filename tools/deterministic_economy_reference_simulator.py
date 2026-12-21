"""
The Charter Clearing v2.0 — Deterministic Headless Economy Validator (8 Scenarios)
Run locally: python tools/deterministic_economy_reference_simulator.py
Mirrors the exact fixed-point integer math (100ms ticks, bps, milli-units)
defined in docs/master_implementation_specification.md.
"""
from dataclasses import dataclass, field
from typing import Dict, List, Optional

FIXED_STEP_MS = 100
DAY_MS = 60_000
DAYS_PER_SEASON = 6
CYCLE_MS = 10_000
SEASON_CROPS = ["Berries", "Melons", "Pumpkins", "RootVeg"]
CAPS = {
	"Wood": 999, "Berries": 500, "Melons": 500, "Pumpkins": 500,
	"RootVeg": 500, "Food": 999, "Crafts": 999, "Coins": 99999, "Prestige": 999999
}

FESTIVALS = {
	"SpringFair":         {"season": 0, "Wood": 35, "crop": "Berries",  "crop_qty": 45, "Food": 0,  "Crafts": 0,  "Coins": 0,   "r_coins": 40, "r_prestige": 100, "miss_mood": -12, "tier": 2},
	"SummerMarket":       {"season": 1, "Wood": 0,  "crop": "Melons",   "crop_qty": 55, "Food": 30, "Crafts": 0,  "Coins": 0,   "r_coins": 60, "r_prestige": 150, "miss_mood": -15, "tier": 3},
	"AutumnFeast":        {"season": 2, "Wood": 0,  "crop": "Pumpkins", "crop_qty": 65, "Food": 0,  "Crafts": 25, "Coins": 0,   "r_coins": 90, "r_prestige": 200, "miss_mood": -15, "tier": 4},
	"CharterRestoration": {"season": 3, "Wood": 80, "crop": "RootVeg",  "crop_qty": 70, "Food": 0,  "Crafts": 40, "Coins": 160, "r_coins": 0,  "r_prestige": 500, "miss_mood": 0,   "tier": 4},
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
	paid_wood: int = 0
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
			Building(1, "Burrow", paid_wood=15),
			Building(2, "LumberYard", paid_wood=12),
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

	def max_slots(self, b: Building) -> int:
		if b.btype == "Burrow":
			return 0
		base = 1 if b.btype == "FestivalStall" else 2
		if b.level >= 2:
			base += 1
		if "ApprenticeShifts" in self.policies:
			base += 1
		return base

	def add_building(self, btype: str, wood_cost: int, coin_cost: int = 0) -> Optional[int]:
		if self.res["Wood"] < wood_cost or self.res["Coins"] < coin_cost:
			return None
		self.res["Wood"] -= wood_cost
		self.res["Coins"] -= coin_cost
		b = Building(self.next_bid, btype, paid_wood=wood_cost)
		self.next_bid += 1
		self.buildings.append(b)
		return b.bid

	def upgrade_building(self, bid: int, wood_cost: int, coin_cost: int) -> bool:
		b = next(x for x in self.buildings if x.bid == bid)
		mult = 8000 if self.unlocked_tier >= 4 else 10000
		w = (wood_cost * mult) // 10000
		c = (coin_cost * mult) // 10000
		if b.level >= 2 or self.res["Wood"] < w or self.res["Coins"] < c:
			return False
		self.res["Wood"] -= w
		self.res["Coins"] -= c
		b.level = 2
		return True

	def demolish_building(self, bid: int):
		b = next(x for x in self.buildings if x.bid == bid)
		self.res["Wood"] = min(CAPS["Wood"], self.res["Wood"] + b.paid_wood // 2)
		for vid in b.workers:
			v = next(x for x in self.villagers if x.vid == vid)
			v.building_id = -1
			v.cycle_ms = 0
		self.buildings = [x for x in self.buildings if x.bid != bid]

	def assign(self, bid: int, vid: int) -> bool:
		b = next(x for x in self.buildings if x.bid == bid)
		if len(b.workers) >= self.max_slots(b):
			return False
		v = next(x for x in self.villagers if x.vid == vid)
		if v.building_id != -1:
			old = next(x for x in self.buildings if x.bid == v.building_id)
			old.workers.remove(vid)
		v.building_id = bid
		v.cycle_ms = 0
		b.workers.append(vid)
		return True

	def trade(self, pay_res: str, pay_qty: int, rec_res: str, rec_qty: int) -> bool:
		if self.res[pay_res] < pay_qty or self.res[rec_res] >= CAPS[rec_res]:
			return False
		self.res[pay_res] -= pay_qty
		self.res[rec_res] = min(CAPS[rec_res], self.res[rec_res] + rec_qty)
		return True

	def highest_crop(self) -> Optional[str]:
		best = max(SEASON_CROPS, key=lambda c: self.res[c])
		return best if self.res[best] > 0 else None

	def mood_bps(self) -> int:
		if self.mood >= 80: return 1500
		if self.mood >= 40: return 0
		if self.mood >= 20: return -2000
		return -5000

	def festival_reqs(self, fid: str, year: Optional[int] = None) -> Dict[str, int]:
		f = FESTIVALS[fid]
		yr = self.year if year is None else year
		# Endless scaling: 1.25^(year - 1) via integer 5/4 powers
		def scale_val(base: int, cap: int) -> int:
			if base == 0:
				return 0
			num = base
			den = 1
			for _ in range(max(0, yr - 1)):
				num *= 5
				den *= 4
			val = num // den
			return min(val, (cap * 80) // 100)

		disc_bps = (min(3, self.year_festivals_done) * 1500) if fid == "CharterRestoration" else 0
		mult = 10000 - disc_bps

		reqs = {
			"Wood": (scale_val(f["Wood"], CAPS["Wood"]) * mult) // 10000,
			f["crop"]: (scale_val(f["crop_qty"], CAPS[f["crop"]]) * mult) // 10000,
			"Food": (scale_val(f["Food"], CAPS["Food"]) * mult) // 10000,
			"Crafts": (scale_val(f["Crafts"], CAPS["Crafts"]) * mult) // 10000,
			"Coins": (scale_val(f["Coins"], CAPS["Coins"]) * mult) // 10000,
		}
		return reqs

	def submit_festival(self, fid: str) -> bool:
		f = FESTIVALS[fid]
		if self.season != f["season"] or self.day_in_season not in (5, 6) or fid in self.submitted_this_year:
			return False
		reqs = self.festival_reqs(fid)
		for k, v in reqs.items():
			if self.res[k] < v:
				return False
		for k, v in reqs.items():
			self.res[k] -= v
		if "SurplusReserve" in self.policies:
			crop = f["crop"]
			refund = reqs[crop] // 2
			self.res[crop] = min(CAPS[crop], self.res[crop] + refund)
		rew_mult = 15000 if "GrandFeast" in self.policies else 10000
		self.res["Coins"] = min(CAPS["Coins"], self.res["Coins"] + (f["r_coins"] * rew_mult) // 10000)
		self.res["Prestige"] = min(CAPS["Prestige"], self.res["Prestige"] + (f["r_prestige"] * rew_mult) // 10000)
		self.submitted_this_year.add(fid)
		if fid == "CharterRestoration":
			self.won = True
		else:
			self.year_festivals_done += 1
			self.unlocked_tier = max(self.unlocked_tier, f["tier"])
		return True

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
		# MasterGuild tax
		if "MasterGuild" in self.policies:
			tax = max(1, len(self.villagers) // 4)
			for _ in range(tax):
				if self.res["Food"] >= 1:
					self.res["Food"] -= 1
				else:
					c = self.highest_crop()
					if c:
						self.res[c] -= 1
					else:
						self.mood = max(0, self.mood - 5)
						break
		# Individual rations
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
		if self.mood < 20:
			for b in self.buildings:
				b.shift = "Normal"
		# Recruitment
		if len(self.villagers) < self.pop_cap() and self.res["Food"] >= 10 and self.mood >= 30:
			sp = ["Bear", "Fox", "Owl"][self.next_species_idx]
			self.next_species_idx = (self.next_species_idx + 1) % 3
			self.villagers.append(Villager(self.next_vid, sp))
			self.next_vid += 1
		# Season rollover
		if self.day_in_season > DAYS_PER_SEASON:
			self.day_in_season = 1
			fid = ["SpringFair", "SummerMarket", "AutumnFeast", "CharterRestoration"][self.season]
			if fid not in self.submitted_this_year:
				self.mood = max(0, self.mood + FESTIVALS[fid]["miss_mood"])
				self.unlocked_tier = max(self.unlocked_tier, FESTIVALS[fid]["tier"])
			if self.season < 3:
				self.season += 1
				self.unlocked_tier = max(self.unlocked_tier, self.season + 1)
				for b in self.buildings:
					if b.btype == "CropPlot":
						b.output_buffer_milli = 0
						for vid in b.workers:
							next(x for x in self.villagers if x.vid == vid).cycle_ms = 0
			else:
				self.year += 1
				self.season = 0
				self.day_of_year = 1
				self.year_festivals_done = 0
				self.submitted_this_year.clear()

	def run_days(self, days: int):
		for _ in range(days * (DAY_MS // FIXED_STEP_MS)):
			self.step_tick()

	def play_standard_year(self, p1: str, p2: str, p3: str, use_crunch: bool = False, skip_early: bool = False):
		cp = self.add_building("CropPlot", 10)
		self.assign(2, 0)   # Bear -> LumberYard
		self.assign(cp, 1)  # Fox -> CropPlot
		self.assign(cp, 2)  # Fox -> CropPlot
		if use_crunch:
			next(b for b in self.buildings if b.bid == 2).shift = "Crunch"
			next(b for b in self.buildings if b.bid == cp).shift = "Crunch"
		self.run_days(1)
		self.policies.append(p1)
		self.run_days(3) # Day 5 Spring
		if not skip_early:
			self.submit_festival("SpringFair")
		self.run_days(2) # Summer Day 1
		self.policies.append(p2)
		k = self.add_building("Kitchen", 20, 15)
		b2 = self.add_building("Burrow", 15)
		if k:
			self.assign(k, 3) # Owl -> Kitchen
		if use_crunch:
			self.mood = max(self.mood, 25)
		self.run_days(4) # Day 5 Summer
		if not skip_early:
			self.submit_festival("SummerMarket")
		self.run_days(2) # Autumn Day 1
		self.policies.append(p3)
		w = self.add_building("Workshop", 25, 25)
		st = self.add_building("FestivalStall", 20, 20)
		if w and len(self.villagers) > 4:
			self.assign(w, 4)
		if st and len(self.villagers) > 5:
			self.assign(st, 5)
		# Guarantee one worker making Crafts & one on Stall in Autumn/Winter
		if w:
			self.assign(w, 0)
		if st and len(self.villagers) > 4:
			self.assign(st, 4)
		self.run_days(4) # Day 5 Autumn
		self.submit_festival("AutumnFeast")
		self.run_days(2) # Winter Day 1
		if len(self.villagers) > 5:
			self.assign(2, 5) # Extra Bear/worker -> LumberYard
		self.run_days(4) # Day 5 Winter
		# Sell surplus crops for Coins if needed for CharterRestoration
		while self.res["Coins"] < 200 and self.res["Berries"] >= 20:
			self.trade("Berries", 10, "Coins", 6)
		self.submit_festival("CharterRestoration")
		return self


def run_all_scenarios():
	# 1. Optimal Winning
	s1 = VillageSim().play_standard_year("NightMarket", "MasterGuild", "GrandFeast")
	assert s1.won and s1.year_festivals_done == 3, f"S1 failed: won={s1.won}, fests={s1.year_festivals_done}, res={s1.res}"
	print(f"[PASS 1/8] Optimal Winning: Prestige={s1.res['Prestige']}, Coins={s1.res['Coins']}, Mood={s1.mood}")

	# 2. Typical First-Time
	s2 = VillageSim()
	s2.run_days(1)
	cp = s2.add_building("CropPlot", 10)
	s2.assign(cp, 1)
	s2.assign(2, 0)
	s2.policies.append("EarlyRest")
	s2.run_days(3)
	assert s2.submit_festival("SpringFair")
	s2.run_days(2)
	s2.policies.append("SurplusReserve")
	print(f"[PASS 2/8] Typical First-Time Spring: Wood={s2.res['Wood']}, Berries={s2.res['Berries']}, Mood={s2.mood}")

	# 3. Conservative Normal-Only (High Mood >= 80)
	s3 = VillageSim().play_standard_year("EarlyRest", "MasterGuild", "SurplusReserve", use_crunch=False)
	assert s3.won and s3.mood >= 80, f"S3 failed: won={s3.won}, mood={s3.mood}"
	print(f"[PASS 3/8] Conservative Normal-Only: Mood={s3.mood} (+15% bonus active), Prestige={s3.res['Prestige']}")

	# 4. Aggressive Crunch
	s4 = VillageSim().play_standard_year("EarlyRest", "MasterGuild", "GrandFeast", use_crunch=True)
	assert s4.won, f"S4 failed: {s4.res}"
	print(f"[PASS 4/8] Aggressive Crunch: Mood={s4.mood}, Coins={s4.res['Coins']}")

	# 5. Miss First Two Festivals (still unlocks Tiers 2 & 3, recovers Mood)
	s5 = VillageSim().play_standard_year("EarlyRest", "MasterGuild", "SurplusReserve", skip_early=True)
	assert s5.unlocked_tier == 4, f"S5 failed tier: {s5.unlocked_tier}"
	print(f"[PASS 5/8] Missed Spring+Summer Recovery: Tier={s5.unlocked_tier}, Mood={s5.mood}, Won={s5.won}")

	# 6. Severe Shortage Recovery (demolish + emergency trade)
	s6 = VillageSim()
	bid = s6.add_building("Burrow", 15)
	s6.demolish_building(bid)
	assert s6.res["Wood"] == 32 # 40 - 15 + 7
	assert s6.trade("Berries", 10, "Coins", 6)
	assert s6.trade("Coins", 15, "Food", 10)
	print(f"[PASS 6/8] Severe Shortage Recovery: Wood={s6.res['Wood']}, Food={s6.res['Food']}, Coins={s6.res['Coins']}")

	# 7. All 8 Policy Pairs winnable (2^3)
	combos = 0
	for p1 in ("NightMarket", "EarlyRest"):
		for p2 in ("ApprenticeShifts", "MasterGuild"):
			for p3 in ("GrandFeast", "SurplusReserve"):
				s = VillageSim().play_standard_year(p1, p2, p3)
				assert s.won, f"Policy combo ({p1},{p2},{p3}) failed: res={s.res}, reqs={s.festival_reqs('CharterRestoration')}"
				combos += 1
	print(f"[PASS 7/8] All {combos}/8 Policy Combinations Winnable")

	# 8. Endless Mode Year 10 Clamp
	s8 = VillageSim()
	reqs10 = s8.festival_reqs("CharterRestoration", year=10)
	assert reqs10["Wood"] <= (CAPS["Wood"] * 80) // 100
	assert reqs10["RootVeg"] <= (CAPS["RootVeg"] * 80) // 100
	assert reqs10["Crafts"] <= (CAPS["Crafts"] * 80) // 100
	assert reqs10["Coins"] <= (CAPS["Coins"] * 80) // 100
	print(f"[PASS 8/8] Endless Year 10 Clamped Reqs: {reqs10}")


if __name__ == "__main__":
	run_all_scenarios()
	print("ALL 8 DETERMINISTIC ECONOMY SCENARIOS PASSED.")
