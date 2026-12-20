# Reference 250: the bike we are building

**Status: complete (2026-12-20), checked against Yamaha's 2027 Owner's Service
Manual.** Bike choice is FINAL. Every number the manual covers now carries
`[manual, OSM 2027 p. X-Y]`. What the manual does not print (rev limit, valve
sizes and timing, conrod length, shock stroke, gas pressure, leverage curve,
triple-clamp offset, mass distribution) stays as listed in "Gaps" at the end. A
number here only changes if a better source contradicts it, and every change goes
in the change log.

## The bike: 2027 Yamaha YZ250F

Model year 2027, standard model (Team Yamaha Blue; Yamaha model YZ250FV, model code
D051, catalogue code YZ250FVL). The Monster Energy Yamaha Racing Edition (model code
D057) is the same machine in different paint.

### Why this bike

- **It is the newest real 250F design you can buy.** Yamaha launched it in June 2026
  as all-new, the first full redesign in 8 years: new engine (finger-follower intake
  valvetrain, higher compression, 700 rpm more rev limit, new dry-sump oiling, new
  gearbox ratios), the YZ450F's aluminium frame design, hydraulic clutch, new rear
  shock. Dealers have had it since September 2026.
- **Both springs are steel coils.** The KYB fork and the KYB shock are coil-spring
  units. A coil is a measured stiffness (N/mm) and a preload: exactly what a physics
  model wants. The standard 2027 KTM 250 SX-F uses an air fork (WP XACT AER), whose
  "spring" is a gas pressure that changes with temperature and stroke.
- **Yamaha publishes the deepest data of any maker.** The 2027 Owner's Service Manual
  lists every gear with its tooth counts, the spring options by rate, fork oil
  volumes and levels, clicker ranges, the sag target, brake bores and the shock's
  overall length, and Yamaha gives it away free on its owner's-manual library.
- Considered and not chosen: the **2027 KTM 250 SX-F Factory Edition** (all-new
  chassis, coil fork, arrives December 2026) is a few months newer but is a limited
  edition with almost no published data. The standard 2027 KTM / Husqvarna / GasGas,
  Honda CRF250R, Kawasaki KX250F and Triumph TF 250-X are older designs carried into
  2027; they are the cross-check column.

### The rule used for numbers

1. The 2027 Owner's Service Manual first, cited by its own page numbers (chapter-page,
   e.g. 2-6), then Yamaha's 2027 spec sheets, the launch briefing and Yamaha's 2027
   parts catalogue.
2. Where 2027 is silent but the catalogue shows the very same part as an earlier
   year, the older value is used and the reason given.
3. Magazine measurements (dyno, scales) are tagged `[measured]`.
4. Anything else is `[typical, confirm]`: a placeholder, never a fact.

### Tags used on every number

| Tag | Meaning |
|---|---|
| `[manual, OSM 2027 p. X-Y]` | Yamaha 2027 YZ250F Owner's Service Manual, page X-Y (the manual's own page numbers) |
| `[manual]` | Official Yamaha 2027 spec sheet / factsheet |
| `[launch briefing]` | Number Yamaha's engineers gave the press at the 2027 launch, as printed by the magazine cited |
| `[catalogue]` | Yamaha's own 2027 parts catalogue (part names carry tooth counts, spring rates and rim sizes), read on Partzilla, or a sprocket maker's fitment catalogue |
| `[carry-over ...]` | Older value for a part that did not change; the reason is given |
| `[measured]` | Measured by a magazine (dyno, scales, tape) |
| `[derived]` | Worked out here from other numbers; the arithmetic is shown |
| `[typical, confirm]` | General knowledge, an older Yamaha, an aftermarket part or another bike: a placeholder that must be replaced |

### Sources (short names used below)

- **OSM27**: Yamaha 2027 YZ250F Owner's Service Manual, LIT-11626-40-30 / D05-2819U-10, first edition April 2026. Free from Yamaha's owner's-manual library (https://www.yamahamotorsports.com/yamaha-manuals). Alex's downloaded copy; Yamaha's terms forbid redistribution, so only numbers and page references are taken here and the PDF is not in the repo. Chapters: 2 specifications, 3 periodic checks and adjustments, 4 chassis, 5 engine, 10 tuning.
- **Y-US**: Yamaha USA 2027 YZ250F specifications, https://yamahamotorsports.com/models/yz250f/specs ; features, https://yamahamotorsports.com/models/yz250f/features
- **Y-EU**: Yamaha Motor Europe 2027 YZ250F factsheet (PDF), https://cdn2.yamaha-motor.eu/prod/product-assets/2027/YZ250F/Factsheets/2027-YZ250F_en.pdf
- **Y-EU26**: the same factsheet for the 2026 model, https://cdn2.yamaha-motor.eu/prod/product-assets/2026/YZ250F/Factsheets/2026-YZ250F_en.pdf
- **Y-JP/MF**: Yamaha Japan's 2027 YZ250F spec table plus the launch interview with Yamaha's engine, clutch, chassis and brake engineers, printed by Motor-Fan (Japan), https://motor-fan.jp/article/1620876/
- **CAT27**: Yamaha 2027 YZ250F parts catalogue (catalogue code yz250f-yz250fvl-d051) on Partzilla: https://www.partzilla.com/catalog/yamaha/motorcycle/2027/yz250f-yz250fvl-d051/ followed by `transmission`, `clutch`, `front-fork`, `rear-suspension`, `rear-arm`, `front-wheel`, `rear-wheel`, `front-brake-caliper`, `front-master-cylinder`. 2024-2026 comparison pages: https://www.revzilla.com/oem/yamaha/2026-yamaha-yz250f/ (same page names).
- **JT**: JT Sprockets fitment catalogue, 2027 YZ250F https://www.jtsprockets.com/catalogue/model/s3685/ ; 2022-2026 https://www.jtsprockets.com/catalogue/model/s3684/
- **BR**: BikeReview (Australia), 2027 YZ250F global first ride with launch technical briefing, https://bikereview.com.au/bike-review-2027-yamaha-yz250f-test-global-first-ride/
- **MCN-AU**: MCNews (Australia) 2027 YZ250F review, https://www.mcnews.com.au/2027-yamaha-yz250f-review/
- **CN-R / CN-S**: Cycle News 2027 YZ250F review, https://www.cyclenews.com/2026/09/article/2027-yamaha-yz250f-review/ ; 2027 250F shootout, https://www.cyclenews.com/2026/11/article/2027-250f-motocross-shootout/
- **KF**: Kris Keefer (PulpMX), 2027 YZ250F baseline suspension settings, https://pulpmx.com/2026/11/16/2027-yamaha-yz250f-baseline-suspension-settings-and-optional-ecu-map/
- **DR26 / DRD**: Dirt Rider 2026 YZ250F technical overview, https://www.dirtrider.com/dirt-bikes/yamaha-yz250f-technical-overview/ ; Dirt Rider dyno tests 2024-2026, https://www.dirtrider.com/tests/yamaha-yz250f-dyno-test-2026 (also -2025, -2024/)
- **OSM15**: Yamaha 2015 YZ250F Owner's Service Manual (older generation; only for the few `[typical, confirm]` values the 2027 manual does not print), https://www.manualslib.com/manual/1161347/Yamaha-Yz250f.html (spec pages 51-53)
- **Y450**: Yamaha USA 2027 YZ450F specifications, https://yamahamotorsports.com/models/yz450f/specs
- **SP6b**: DaDirt's own tyre numbers, `docs/SoilPhysics.md` section 6b

---

## Quick reference: the numbers to build from first

| | Value | Tag |
|---|---|---|
| Bore × stroke | 77.0 × 53.6 mm (249.6 cm³) | `[manual, OSM 2027 p. 2-2]` |
| Compression ratio | 14.1 : 1 | `[manual, OSM 2027 p. 2-2]` |
| Primary reduction | 68/19 = 3.579 | `[manual, OSM 2027 p. 2-4]` |
| Gears 1-5 | 29/14, 27/16, 23/16, 24/20, 20/20 = 2.071, 1.688, 1.438, 1.200, 1.000 | `[manual, OSM 2027 p. 2-4]` |
| Final drive | 49/13 = 3.769; 520 non-sealed chain, 114 links | `[manual, OSM 2027 p. 2-4, 2-7]` |
| Power / torque curve | 2026 engine, rear wheel: 39.5 hp (29.5 kW) @ 12 800; 18.4 lb-ft (24.9 N·m) @ 10 000; full table in 2b | `[measured]` |
| Rev limit | 2026 + 700 rpm; working value 14 700 rpm (the manual prints no limit) | `[manual]` / `[typical, confirm]` |
| Idle speed | 1900-2100 rpm | `[manual, OSM 2027 p. 2-4]` |
| Curb mass | 107 kg (full 6.2 L tank) | `[manual, OSM 2027 p. 2-1]` |
| Wheelbase | 1480 mm | `[manual, OSM 2027 p. 2-1]` |
| Caster / trail | 27.0° / 120 mm | `[manual, OSM 2027 p. 2-5]` |
| Fork | KYB SSS coil, 310 mm travel; spring 4.7 N/mm per leg (options 4.5-5.1) | `[manual, OSM 2027 p. 2-6, 10-3]` |
| Fork oil per leg | Yamaha Suspension Oil S1: damper 216 cm³ + outer 275.0 cm³ (adjustable 260-365); 481.0 cm³ total | `[manual, OSM 2027 p. 2-6, 4-49, 4-55]` |
| Shock | spring 54 N/mm (options 52-60), preload 7.0 mm, overall length 460.5 mm | `[manual, OSM 2027 p. 10-4]` |
| Rear wheel travel | **295 mm** (settled) | `[manual, OSM 2027 p. 2-6]` |
| Race sag (rider aboard) | 90-100 mm | `[manual, OSM 2027 p. 10-3]` |
| Rims / tyres | 21 × 1.6 / 19 × 2.15; Dunlop MX33 80/100-21 51M / 110/90-19 62M, tube type, 100 kPa | `[manual, OSM 2027 p. 2-5]` |
| Brakes | discs 270 / 220 mm; front master 9.52 mm, caliper 2 × 25.40 mm; rear master 9.5 mm, caliper 1 × 22.65 mm | `[manual]` / `[manual, OSM 2027 p. 2-5]` |

---

## 1. Whole bike

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Wheelbase | 1480 mm | `[manual, OSM 2027 p. 2-1]` | Same in Y-EU, Y-JP/MF, Y-US |
| Caster angle (rake) | 27.0° (2026: 27°25′) | `[manual, OSM 2027 p. 2-5]` | Y-EU's 26.9° was rounding |
| Trail | 120 mm (2026: 123 mm) | `[manual, OSM 2027 p. 2-5]` | Y-EU's 119 mm was rounding |
| Triple-clamp offset | not printed in the OSM | | Cross-check: KTM 22 mm |
| Fork top end above the upper clamp | 2 mm (standard) | `[manual, OSM 2027 p. 4-56]` | How far the fork tube top sits above the upper bracket; KF's "2 mm" baseline is this stock setting |
| Steering lock | 43° each side (2015 YZ250F) | `[typical, confirm]` | OSM15; not printed in OSM27. Kawasaki KX250F 42° |
| Overall length × width × height | 2185 × 825 × 1275 mm | `[manual, OSM 2027 p. 2-1]` | |
| Seat height | 970 mm | `[manual, OSM 2027 p. 2-1]` | Settles Y-EU's 965 |
| Ground clearance | 350 mm | `[manual, OSM 2027 p. 2-1]` | |
| Curb mass (oil, coolant, full tank) | 107 kg (2026: 105 kg) | `[manual, OSM 2027 p. 2-1]` | |
| Fuel tank capacity | 6.2 L; unleaded, RON 95 (E10 acceptable) | `[manual, OSM 2027 p. 2-2]` | |
| Fuel mass, full tank | 4.6 kg | `[derived]` | 6.2 L × 0.74 kg/L (petrol density, `[typical, confirm]`) = 4.59 kg |
| Mass without fuel | 102.4 kg | `[derived]` | 107 − 4.6 (still has oil and coolant) |
| Battery | BR98, 12 V, 2.4 Ah (5 h rate) | `[manual, OSM 2027 p. 2-8]` | |
| Frame | Aluminium bilateral beam, same design as the YZ450F but optimised for the 250 (lower head pipe, revised tank rails, thinner front downtube, 250-specific engine mounts). Yamaha's type code: "semi double cradle" | `[manual]` | Y-EU, Y-JP/MF, BR |
| Swingarm | Aluminium | `[manual]` | BR |
| Weight distribution, centre of mass height, swingarm length | not printed in the OSM | | Cross-check: Honda CRF250R 48.6 % front / 51.4 % rear (full tank), swingarm 585.2 mm |

## 2. Engine

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Layout | Single cylinder, 4-stroke, liquid-cooled, DOHC, 4 valves, dry sump (new for 2027; 2026 was wet sump) | `[manual, OSM 2027 p. 2-2]` | Y-EU26 for 2026 |
| Bore × stroke | 77.0 × 53.6 mm | `[manual, OSM 2027 p. 2-2]` | |
| Displacement | 249.6 cm³ (Yamaha prints 250 cm³) | `[derived]` | π/4 × 7.70² × 5.36 cm |
| Bore/stroke ratio | 1.437 | `[derived]` | 77.0 / 53.6 |
| Compression ratio | 14.1 : 1 (2026: 13.8 : 1) | `[manual, OSM 2027 p. 2-2]` | |
| Cylinder bore (new) / wear limit | 77.000-77.010 mm / 77.060 mm | `[manual, OSM 2027 p. 2-3]` | |
| Piston diameter | 76.955-76.970 mm (measured 4.5 mm up from the skirt bottom); piston-to-cylinder clearance 0.030-0.055 mm | `[manual, OSM 2027 p. 2-3]` | |
| Piston pin | 17 mm nominal: pin OD limit 16.971 mm, pin bore ID limit 17.043 mm, clearance 0.002-0.022 mm | `[manual, OSM 2027 p. 2-3]` | "17 mm nominal" is read from the limits `[derived]`; BR said the pin grew for 2027. Honda uses 16 mm |
| Piston rings | Top ring end-gap limit 0.45 mm; side clearance 0.030-0.065 mm (limit 0.115) | `[manual, OSM 2027 p. 2-3]` | |
| Connecting rod | Plain big-end bearing, oil clearance 0.028-0.045 mm, colour-coded shells | `[manual, OSM 2027 p. 2-3]` | Length not printed |
| Crankshaft | Assembly width 55.93-56.00 mm; runout limit 0.030 mm; a shaft diameter up from 30 to 32 mm, crank 3 % lighter; balancer shaft fitted | `[manual, OSM 2027 p. 2-3]` / `[launch briefing]` | BR for the 32 mm and −3 %; balancer from the OSM chapter list (5-91) |
| Throttle body | Mikuni, 44 mm bore, single injector (ID mark BMF1); fuel pressure at idle 300-390 kPa | `[manual]` / `[manual, OSM 2027 p. 2-4]` | Y-US for the bore |
| Idle speed | 1900-2100 rpm (coolant 70-80 °C) | `[manual, OSM 2027 p. 2-4]` | |
| Ignition | TCI; timing 8.0-12.0° BTDC at 2000 rpm; spark plug NGK LMAR9E-J, gap 0.6-0.7 mm | `[manual, OSM 2027 p. 2-8, 2-2]` | |
| Start | Electric starter; decompressor release 2.1× the 2026 amount | `[manual, OSM 2027 p. 2-2]` / `[launch briefing]` | Y-JP/MF |
| Rev limit | **2026 limit + 700 rpm** `[manual]`. Not printed in the OSM. Working value **14 700 rpm** `[typical, confirm]` | | Y-EU for the +700. Basis: Yamaha's 2025 launch control is adjustable "between 6,000 rpm and 14,000 rpm" (https://www.yamahamotorsports.com/models/25-yz250f/features); Off1.jp estimates "about 14 000 before, approaching 15 000 now" (https://www.off1.jp/_ct/17843745); Dirt Rider's 2026 runs stop at about 13 250 rpm |
| Mean piston speed at the working limit | 26.3 m/s | `[derived]` | 2 × 0.0536 m × 14 700 / 60 |
| Intake valvetrain | Rocker arm with finger follower (first on a YZ), double valve springs: inner spring free-length limit 35.57 mm, outer 31.09 mm | `[launch briefing]` / `[manual, OSM 2027 p. 2-3]` | Y-JP/MF, BR |
| Exhaust valvetrain | Direct-acting bucket with shim pad, single spring, free-length limit 34.92 mm | `[launch briefing]` / `[manual, OSM 2027 p. 2-3]` | |
| Valve stems | Intake 5.0 mm guide (5.000-5.012 mm; stem limit 4.945 mm); exhaust 4.5 mm guide (4.500-4.512 mm; stem limit 4.430 mm); seat contact width limit 1.6 mm | `[manual, OSM 2027 p. 2-3]` | |
| Valve clearance (cold) | Intake 0.12-0.19 mm; exhaust 0.17-0.24 mm | `[manual, OSM 2027 p. 2-3]` | |
| Intake valve lift | 10.2 mm (2026: 9.6 mm) | `[launch briefing]` | Y-JP/MF. Not printed in the OSM |
| Camshafts | Journal 22.002-22.015 mm; lobe height limit intake 35.530 mm, exhaust 33.760 mm | `[manual, OSM 2027 p. 2-2]` | Lobe heights alone do not give lift (base circle not printed) |
| Valvetrain equivalent mass | −16 % vs 2026 | `[launch briefing]` | Y-JP/MF |
| Valve head sizes, valve material, valve timing | not printed in the OSM | | Cross-check: KTM 32.5 in / 27.5 ex; Honda 33 in / 26 ex (titanium) |
| Cam drive | Cam sprockets 34 T, crank sprocket 17 T, chain 118 links; tensioner in the cylinder head | `[launch briefing]` | BR, MCN-AU. 34 / 17 = 2.000 |
| Generator | AC magneto, 14.0 V / 7.1 A at 5000 rpm (≈ 99 W); rotor heavier than 2026 | `[manual, OSM 2027 p. 2-8]` / `[launch briefing]` | BR for the rotor |
| Engine oil | Dry sump. 0.92 L at an oil change, 0.96 L with filter, 1.20 L total; SAE 10W-40 to 20W-50, JASO MA | `[manual, OSM 2027 p. 2-2]` | 2026: 0.95 L, wet sump (Y-EU26) |
| Coolant | 0.94 L, 1 : 1 coolant : water; radiator cap opens at 107.9-137.3 kPa | `[manual, OSM 2027 p. 2-2, 3-23]` | |
| Power and torque | Yamaha publishes none. See 2b | | |

### 2b. Dyno curve

**No measured dyno test of the 2027 YZ250F has been published (checked 2026-12-20:
Dirt Rider, Motocross Action, Cycle News, Vital MX, PulpMX, MotoOnline, MCNews,
Transmoto, Dirt Bike).** The curve below is the **2026** engine `[measured]`; use it
as the starting shape for 2027 and tag anything built on it `[typical, confirm]`.
The 2027 engine has more compression (14.1 vs 13.8), more intake lift (10.2 vs
9.6 mm) and 700 rpm more rev limit, so expect the 2027 curve to carry on further
past 13 000 rpm; Yamaha claims more power and torque "across the entire rev range"
but gives no number.

How it was measured: Dirt Rider's in-house **Dynojet 250i**, a rear-wheel inertia
dyno; correction standard not stated. A Dynojet measures power at the rear wheel and
prints "torque" as that power divided by engine rpm, so the torque column is the
crank torque **after** clutch, gearbox and chain losses, not the crank torque itself.

How the numbers were read: Dirt Rider publishes only the peaks (39.5 hp @ 12 800,
18.4 lb-ft @ 10 000). Our research pass read the full curve off Dirt Rider's chart
image (https://i0.wp.com/www.dirtrider.com/wp-content/uploads/2026/10/01-2026-yamaha-yz250f-dyno-chart.jpg),
calibrated to the gridlines: about ±0.3 hp, ±0.2 lb-ft, ±50 rpm. The hp column
agrees with hp = lb-ft × rpm / 5252 to within 0.4 on every row (last column). The
chart's top is a flat, noisy plateau from 12 100 to 13 200 rpm; the printed peak rpm
(12 800) sits inside it.

| rpm | hp | kW | lb-ft | N·m | check: lb-ft × rpm / 5252 |
|---|---|---|---|---|---|
| 2500 | 4.2 | 3.1 | 8.8 (start of run, rising) | 11.9 | 4.2 |
| 3000 | 6.6 | 4.9 | 11.6 | 15.7 | 6.6 |
| 3500 | 8.1 | 6.0 | 11.9 | 16.1 | 7.9 |
| 4000 | 9.3 | 6.9 | 12.4 | 16.8 | 9.4 |
| 4500 | 10.8 | 8.1 | 12.5 | 16.9 | 10.7 |
| 5000 | 12.1 | 9.0 | 12.6 (interpolated) | 17.1 | 12.0 |
| 5500 | 13.2 | 9.8 | 12.8 (interpolated) | 17.4 | 13.4 |
| 6000 | 16.0 | 11.9 | 13.8 | 18.7 | 15.8 |
| 6500 | 19.4 | 14.5 | 15.7 | 21.3 | 19.4 |
| 7000 | 22.4 | 16.7 | 16.6 | 22.5 | 22.1 |
| 7500 | 25.0 | 18.6 | 17.4 | 23.6 | 24.8 |
| 8000 | 27.6 | 20.6 | 18.1 | 24.5 | 27.6 |
| 8500 | 29.5 | 22.0 | 18.3 | 24.8 | 29.6 |
| 9000 | 31.0 | 23.1 | 18.1 | 24.5 | 31.0 |
| 9500 | 33.0 | 24.6 | 18.3 | 24.8 | 33.1 |
| 10000 | 34.9 | 26.0 | 18.3 | 24.8 | 34.8 |
| 10500 | 36.6 | 27.3 | 18.1 | 24.5 | 36.2 |
| 11000 | 37.4 | 27.9 | 17.9 | 24.3 | 37.5 |
| 11500 | 38.3 | 28.6 | 17.5 | 23.7 | 38.3 |
| 12000 | 39.2 | 29.2 | 17.1 | 23.2 | 39.1 |
| 12500 | 39.0 | 29.1 | 16.5 | 22.4 | 39.3 |
| 13000 | 39.1 | 29.2 | 15.9 | 21.6 | 39.4 |
| 13250 (end of run) | 39.1 | 29.2 | ≈15.6 | 21.2 | 39.4 |

Other measured YZ250F peaks, for spread (`[measured]`):

| Model year / dyno | Peak power | Peak torque | Source |
|---|---|---|---|
| 2025, Dirt Rider Dynojet 250i | 38.3 hp @ 12 300 | 18.0 lb-ft @ 10 000 | https://www.dirtrider.com/tests/yamaha-yz250f-dyno-test-2025 |
| 2024, Dirt Rider Dynojet 250i | 39.2 hp @ 13 000 | 17.9 lb-ft @ 10 200 | https://www.dirtrider.com/tests/yamaha-yz250f-dyno-test-2024/ |
| 2025, Dirt Bike magazine, Pro Circuit dyno | 41.62 @ 12 880 | 19.49 @ 10 100 | https://dirtbikemagazine.com/250-motocross-bikes-on-the-dyno-the-wrap/ (units and correction not stated; this dyno reads about 2 hp higher than Dirt Rider's on every bike) |

The 2025 and 2024 curves were digitised the same way and sit within about 1 hp of
the 2026 curve everywhere.

## 3. Clutch and transmission

| Stage | Teeth (driven / driving) | Ratio | Tag |
|---|---|---|---|
| Primary reduction (crank gear → clutch basket gear) | 68 / 19 | 3.579 | `[manual, OSM 2027 p. 2-4]` |
| 1st gear | 29 / 14 | 2.071 | `[manual, OSM 2027 p. 2-4]` |
| 2nd gear | 27 / 16 | 1.688 | `[manual, OSM 2027 p. 2-4]` `[catalogue]` |
| 3rd gear | 23 / 16 | 1.438 | `[manual, OSM 2027 p. 2-4]` `[catalogue]` |
| 4th gear | 24 / 20 | 1.200 | `[manual, OSM 2027 p. 2-4]` `[catalogue]` |
| 5th gear | 20 / 20 | 1.000 | `[manual, OSM 2027 p. 2-4]` `[catalogue]` |
| Secondary (final) reduction, rear / front sprocket | 49 / 13 | 3.769 | `[manual, OSM 2027 p. 2-4, 10-1]` |

Optional rear sprockets Yamaha lists: 47, 48, 49 (STD), 50, 51, 52 T; front 13 T
(STD). `[manual, OSM 2027 p. 10-1]`

The 2026 gearbox was different (2nd 28/16 = 1.750, 5th 25/24 = 1.042, final 50/13;
RevZilla 2026 catalogue, JT): do not mix the two.

Derived from the table above (`[derived]`):

| Gear | Overall ratio, crank turns per rear-wheel turn = 3.5789 × gear × 3.7692 | Road speed per 1000 rpm (680.6 mm rear tyre) | At 14 700 rpm (working limit) |
|---|---|---|---|
| 1st | 27.94 | 4.59 km/h | 67.5 km/h |
| 2nd | 22.76 | 5.64 km/h | 82.8 km/h |
| 3rd | 19.39 | 6.62 km/h | 97.3 km/h |
| 4th | 16.19 | 7.93 km/h | 116.5 km/h |
| 5th | 13.49 | 9.51 km/h | 139.8 km/h |

- Gear steps (ratio of neighbouring gears): 1→2 1.228, 2→3 1.174, 3→4 1.198, 4→5 1.200.
- Rear tyre diameter used: 19 × 25.4 + 2 × 0.90 × 110 = 680.6 mm, the same 680 mm as
  SP6b. Unloaded size-code diameter; the loaded rolling radius is a little smaller.
- Sanity check against the class: overall 1st-gear ratio is 27.94 on the Yamaha,
  27.94 on the Honda, 26.90 on the KTM and 26.76 on the Kawasaki; overall top gear
  13.49 / 13.51 / 13.01 / 13.46. The Yamaha sits right in the class.

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Gearbox type | Constant mesh 5-speed, return shift; tri-shaft layout with vertically stacked shafts | `[manual, OSM 2027 p. 2-4]` | Layout from Y-EU, BR |
| Clutch | Wet multiple-disc, hydraulic (Nissin, DOT 4 fluid), the YZ450F's clutch; one disc (diaphragm) spring; primary driven gear and basket one steel part; a rubber absorber (cush damper) in the clutch boss | `[manual, OSM 2027 p. 2-4, 2-5, 5-58]` | Y-EU, Y-JP/MF, CN-R |
| Friction plates | 8: friction plate 1 × 4 and friction plate 2 × 4, each 2.12-2.28 mm thick (wear limit 2.02 mm) | `[manual, OSM 2027 p. 2-4]` | 2026 had 8 too |
| Steel (clutch) plates | Clutch plate 1 × 7, 1.35-1.45 mm; clutch plate 2 × 2, 0.93-1.07 mm; warpage limit 0.10 mm | `[manual, OSM 2027 p. 2-4, 5-58]` | |
| Clutch disc spring | Free height 4.59 mm (limit 4.36 mm). Force not printed | `[manual, OSM 2027 p. 2-4]` | More load than the YZ450F's (Y-US features) |
| Clutch pack width | 58.4 mm (2026: 68.4 mm) | `[launch briefing]` | Y-JP/MF |
| Clutch lever load | Peak −13 % vs 2026 | `[launch briefing]` | Y-JP/MF |
| Chain | 520, non-sealed, 114 links (DID 520DMS); slack 50.0-60.0 mm on a stand; 15-link wear limit 242.9 mm | `[manual, OSM 2027 p. 2-7]` | CAT27 for the DID part. Chain length 114 × 15.875 = 1809.75 mm `[derived]` |

## 4. Front suspension

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Fork | KYB Speed-Sensitive System (SSS), inverted, coil spring, hydraulic damper, closed damper (cartridge) assembly with a base valve; compression adjuster is a tool-free knob | `[manual, OSM 2027 p. 2-6, 4-46]` | Y-US for SSS |
| What is new for 2027 | Fork assemblies, damper cylinder and valve are new 250-specific parts; inner tubes are shared with 2026 and with the 2027 YZ450F | `[catalogue]` | CAT27 |
| Inner tube diameter | 48 mm | `[carry-over, magazine]` | Not printed in OSM27. DR26 "KYB SSS, 48 mm"; the 2027 inner tubes are the 2026 part numbers |
| Travel | 310 mm | `[manual, OSM 2027 p. 2-6]` | |
| **Spring rate** | **4.7 N/mm** per leg (STD) | `[manual, OSM 2027 p. 10-3]` | Also CAT27 "K=4.7", part BR9-23141-40 |
| Spring options | 4.5, 4.6, 4.7 (STD), 4.8, 4.9, 5.0, 5.1 N/mm (BR9-23141-20 … -80, identified by slits on the spring end) | `[manual, OSM 2027 p. 10-3]` | The 2027 YZ450F runs the 5.0 |
| Spring free length | Service limit 492.0 mm; the new length is not printed | `[manual, OSM 2027 p. 2-6, 4-48]` | Working value 497 mm `[typical, confirm]`: the 2015 manual paired the same 492.0 limit with 497.0 new |
| Oil | Yamaha Suspension Oil S1 | `[manual, OSM 2027 p. 2-6]` | |
| Oil, damper assembly (inner) | 216 cm³; oil level 145-148 mm below the top of the fully extended damper assembly | `[manual, OSM 2027 p. 4-49, 4-50]` | |
| Oil, fork leg (outer chamber) | 275.0 cm³ standard; adjustable 260-365 cm³ in 5 cm³ steps (more oil stiffens the air spring near full stroke) | `[manual, OSM 2027 p. 4-55, 10-2]` | |
| Oil per leg, total | 481.0 cm³ | `[manual, OSM 2027 p. 2-6]` | 216 + 275 = 491; about 10 cm³ overflows out of the damper during assembly (p. 4-51) |
| Rebound clicker | 20 clicks range; standard 12 clicks out from fully in | `[manual, OSM 2027 p. 2-6, 3-30]` | |
| Compression clicker | 20 clicks range; standard 12 clicks out from fully in | `[manual, OSM 2027 p. 2-6, 3-30]` | |
| Damper adjuster gap | 0.5-1.0 mm between adjuster and locknut | `[manual, OSM 2027 p. 4-54]` | Assembly detail; listed because it changes damping |
| Tester baseline (not stock) | compression 10 out, rebound 10 out | `[measured]` | KF |

## 5. Rear suspension and linkage

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Shock | KYB, coil spring, gas-hydraulic damper, new for 2027 (assembly D05-22200; new base valve and piston); low-speed compression is a hand-turned knob | `[manual, OSM 2027 p. 2-6]` `[catalogue]` | Y-US, BR |
| **Rear wheel travel** | **295 mm** (11.6 in). **Settled**: Yamaha USA's 312 mm is wrong for 2027 | `[manual, OSM 2027 p. 2-6]` | Agrees with Y-EU, BR, MCN-AU |
| **Spring rate** | **54 N/mm** (STD) | `[manual, OSM 2027 p. 10-4]` | Also CAT27 "K=54" |
| Spring options | 52 (yellow), 54 (pink), 56 (white), 58 (gold), 60 (brown) N/mm; parts BR9-22212-00 / -10 / -A0 / -B0 / -40 | `[manual, OSM 2027 p. 10-4]` | Colour is the I.D. mark on the spring end. (The bike's own STD spring is catalogued as D02-22212 "K=54 SILVER") |
| Spring preload | Turned in from free length: minimum 1.5 mm, **standard 7.0 mm**, maximum 18.0 mm; one turn of the adjusting ring = 1.5 mm | `[manual, OSM 2027 p. 2-6, 3-32, 10-4]` | |
| Preload force at standard | 378 N (range 81-972 N) | `[derived]` | 54 N/mm × 7.0 mm (× 1.5 and × 18.0) |
| Shock overall length (eye to eye) | 460.5 mm | `[manual, OSM 2027 p. 10-4]` | Yamaha's limit for any replacement shock |
| Shock stroke | not printed in the OSM; 137 mm (metal to metal) on the Öhlins replacement built to these mounts | `[typical, confirm]` | https://www.teknikmotorsport.com/ohlins-dmx1221-ttx-flow-dv-shock-rear-for-yamaha-yz-250f-2025 (460 mm eye to eye, so the mounts match) |
| Average leverage ratio | 2.15 | `[derived]` | 295 / 137, with the stroke still `[typical, confirm]` |
| Spring free length | not printed in the OSM; 275 mm (2015) | `[typical, confirm]` | OSM15 |
| Gas (nitrogen) pressure | not printed in the OSM (it only warns the unit holds high-pressure nitrogen); 980 kPa (2015) | `[typical, confirm]` | OSM15; a tuning database gives 142 psi = 979 kPa for 2025-2026 |
| Rebound clicker | 30 clicks range; standard 13 clicks out | `[manual, OSM 2027 p. 2-6, 3-32]` | |
| High-speed compression | 2 turns range; standard 1 5/8 turns out | `[manual, OSM 2027 p. 2-7, 3-33]` | |
| Low-speed compression | 20 clicks range; standard 8 clicks out | `[manual, OSM 2027 p. 2-7, 3-33]` | |
| **Race sag** (rider aboard, "sunken length") | **90-100 mm** standard; 95-100 mm to lower the rear, 90-95 mm to raise it | `[manual, OSM 2027 p. 10-3, 10-6]` | Measured axle to a mark on the rear fender, stand vs rider aboard |
| Linkage type | Yamaha "Monocross" rising-rate link: relay arm plus connecting rod | `[manual]` | Y-EU26; MXA ("stiffer, rising-rate linkage ratio" since 2025) |
| Linkage parts | Relay arm D02-2217A (new in 2025, unchanged 2025-2027); connecting rod BR9-2217F (unchanged 2024-2027) | `[catalogue]` | CAT27; no linkage change for 2027 |
| Connecting rod length | 142.0 mm eye to eye | `[typical, confirm]` | Mojo Motosport / Pro Circuit listing "Stock length for the YZ250F/450F is 142.0 mm" (same Yamaha part through 2027), https://mojomotosport.com/products/1302-0335 ; not printed in the OSM |
| Leverage curve, pivot coordinates | not printed in the OSM or anywhere found | | Needs a measured bike or a tuner's curve |
| Tester baseline (not stock) | sag 103 mm, LSC 9 out, HSC 1.75 turns out, rebound 11 out | `[measured]` | KF |

## 6. Wheels and tyres

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Front rim | 21 × 1.6, spoked, aluminium | `[manual, OSM 2027 p. 2-5]` | CAT27 "RIM (160-21)" |
| Rear rim | 19 × 2.15, spoked, aluminium | `[manual, OSM 2027 p. 2-5]` | CAT27 "RIM (215-19)" |
| Rim runout limits | 2.0 mm radial and lateral; axle bend limit 0.50 mm | `[manual, OSM 2027 p. 2-5]` | |
| Front tyre | 80/100-21 51M, tube type, Dunlop MX33(F) | `[manual, OSM 2027 p. 2-5]` | CAT27 names the front "MX33F" |
| Rear tyre | 110/90-19 62M, tube type, Dunlop MX33 | `[manual, OSM 2027 p. 2-5]` | |
| Tyre pressure, standard (cold) | 100 kPa (15 psi) front and rear | `[manual, OSM 2027 p. 2-5]` | |
| Tyre pressure, tuning range | 60-80 kPa for rain, mud, sand or slippery ground; 100-120 kPa for stony or hard ground | `[manual, OSM 2027 p. 10-1]` | SP6b's 83 / 90 kPa sit at the soft end of Yamaha's range, as racers run |
| Tyre geometry, mass, spring | Use SP6b: rear 680 mm diameter, 5.5 kg; front 693 mm, 3.8 kg | (see SP6b) | DaDirt already models exactly these two sizes and the MX33 |
| Spokes | 36 per wheel | `[typical, confirm]` | Not printed in the OSM; YZ250F replacement spoke kits are 3 × 12 = 36 per wheel. Gauge not published |
| Wheel masses | not published | | Use SP6b's built-up wheel masses |

## 7. Brakes

| Quantity | Value | Tag | Source / note |
|---|---|---|---|
| Front disc | Ø 270 mm, single, hydraulic; new mounting design for 2027 | `[manual]` | Y-EU, Y-US features. Diameter is not printed in the OSM |
| Front caliper | 2 pistons, both Ø 25.40 mm, one side (sliding caliper) | `[manual, OSM 2027 p. 2-5]` | Replaces the 2015-manual placeholder (2 × 22.65 mm), which was wrong for this bike |
| Front master cylinder | Ø 9.52 mm | `[manual, OSM 2027 p. 2-5]` | |
| Front hydraulic ratio | 14.24 | `[derived]` | 2 × 25.40² / 9.52² = 14.237. Pad clamp force = lever-pushrod force × 14.24 |
| Rear disc | Ø 220 mm (2026: 240 mm) | `[manual]` | Y-EU, Y-JP/MF |
| Rear caliper | 1 piston, Ø 22.65 mm (2026: 25.4 mm) | `[manual, OSM 2027 p. 2-5]` | The launch briefing rounded it to 22.7 |
| Rear master cylinder | Ø 9.5 mm (2026: 11.0 mm) | `[manual, OSM 2027 p. 2-5]` | |
| Rear hydraulic ratio | 5.68 | `[derived]` | 22.65² / 9.5² = 5.684 (2026: 5.332) |
| Disc thickness limits | front 2.5 mm, rear 3.5 mm; runout limit 0.15 mm (on the wheel) | `[manual, OSM 2027 p. 2-5]` | New thickness not printed |
| Pad lining limit | 1.0 mm front and rear | `[manual, OSM 2027 p. 2-5]` | New thickness not printed |
| Fluid | DOT 4 (brakes and clutch) | `[manual, OSM 2027 p. 2-5]` | |
| Front brake lever position | 100 mm standard, adjustable 86-105 mm | `[manual, OSM 2027 p. 3-24]` | Lever reach from the grip |
| Rear system mass | −180 g vs 2026 | `[launch briefing]` | Y-JP/MF, BR |

## 8. Electronics that matter for physics

- Ignition TCI, timing 8.0-12.0° BTDC at 2000 rpm; ECU model D050.
  `[manual, OSM 2027 p. 2-8]`
- Two maps switchable on the handlebar, launch control system (map can change while
  launch control is on). `[manual, OSM 2027 p. 1-25 and the launch-control pages]`
- Yamaha Power Tuner app: three-level traction control, adjustable launch control
  (both revised for 2027), ECU lock. `[manual]` Y-US features, BR.
- Launch control (2025-2026): rpm limit adjustable in 500 rpm steps from 6000 to
  14 000 rpm. `[manual]` https://www.yamahamotorsports.com/models/25-yz250f/features .
  The 2027 range is not published.

---

## Cross-check: other 250Fs (model year 2027 unless marked)

KTM numbers are from KTM's 2026 owner's manual (the 2027 standard bike is a carry-over
and its 2027 spec page repeats them). Honda numbers are from Honda's 2026 Competition
Handbook and Honda Japan's 2027 spec table. Ratios marked * are computed from OEM
tooth counts.

| | **Yamaha YZ250F** | KTM 250 SX-F (std) | KTM 250 SX-F Factory Ed. | Honda CRF250R | Kawasaki KX250F | Triumph TF 250-X |
|---|---|---|---|---|---|---|
| Bore × stroke, mm | **77.0 × 53.6** | 81 × 48.5 | 81.0 × 48.5 | 79.0 × 50.9 | 78.0 × 52.2 | 78 × 52.3 |
| Compression | **14.1** | 14.5 | 15.5 | 13.9 | 14.0 (UK, AU) / 14.1 (LatAm) | 14.4 |
| Valves in / ex, mm | not published | 32.5 / 27.5 | – | 33 / 26 titanium | – | Del West titanium |
| Rev limit, rpm | 2026 + 700 | – | 14 500 | – | – | – |
| Idle, rpm | **1900-2100** | 2250-2350 | – | – | – | – |
| Primary | **3.579 (68/19)** | 3.000* (72/24) | 3.000* (72/24) | 3.047 | 3.350 (67/20) | – |
| 1st / 2nd / 3rd / 4th / 5th | **2.071 / 1.688 / 1.438 / 1.200 / 1.000** | 2.462* / 2.000* / 1.647* / 1.368* / 1.190* (32/13, 32/16, 28/17, 26/19, 25/21) | – | 2.384 / 1.933 / 1.600 / 1.350 / 1.153 | 2.077 / 1.688 / 1.438 / 1.235 / 1.045 (27/13, 27/16, 23/16, 21/17, 23/22) | – |
| Final drive | **49/13 = 3.769** | 51/14 (US) = 3.643*, 52/14 (EU) | – | 50/13 = 3.846 | 50/13 = 3.846 | 48/13 = 3.692 |
| Clutch | **hydraulic, diaphragm spring, 8 friction plates** | hydraulic (Brembo), DS | hydraulic (Brembo) | cable, 5 coil springs, 9 friction plates | hydraulic | hydraulic (Brembo), Belleville |
| Fork | **KYB SSS 48 coil, 310** | WP XACT AER 48 air, 310; 10.3 bar std | WP XACT 48 coil, 312.5 | Showa 49 coil, 310 | Showa 49 coil, 305 | KYB AOS 48 coil, 310 |
| Fork spring, N/mm | **4.7 (4.5-5.1)** | air | – (2026 FE coil: 5.0) | 4.8 (4.6 / 5.0 options) | – (tester quotes 5.0) | 4.7 (magazine) |
| Fork oil per leg | **S1: 216 damper + 275 outer = 481 cm³** | SAE 4: 240 outer + 380 cartridge | – | 5W: 317 outer + 248 damper | – | – |
| Shock spring, N/mm | **54 (52-60)** | 42 (39 / 45 options) | – (2026 FE: 39-51 range) | 50 (48 / 52 options) | – (tester quotes 54) | 56 (magazine) |
| Shock length, mm | **460.5** | 456.3 (installed) | – | – | – | – |
| Rear travel, mm | **295** | 300 | 317 | 308 | 307 | 305 |
| Race sag, mm | **90-100** | 105 | – | 100 | 104 (tester) | – |
| Rake / trail | **27.0° / 120 mm** | 26.1° (63.9° head) / –; offset 22 mm | 26.1°; offset 22 or 24 mm | 27°33′ / 117 mm | 27.0° / 118 mm | 27.4° / ≈117 mm |
| Wheelbase, mm | **1480** | 1493 ± 10 | ≈1499 (59.0 in) | 1483 | 1485 | 1492 |
| Mass | **107 kg curb** | 101.5 kg without fuel | 103 kg without fuel | 107 kg full tank; 102 kg dry | 109.5-110 kg curb; 105.0 without fuel | 104 kg (magazine) |
| Fuel, L | **6.2** | 7.2 | 7.3 | 6.3 | 6.2 | 7 |
| Discs F / R, mm | **270 / 220** | 260 / 220 | 260 / 220 | 260 / 240 | 270 / 240 | 260 / 220 |
| Front caliper pistons, mm | **2 × 25.40** | – | – | 30 + 27 | – | 2 × 24 |
| Rims F / R | **1.6×21 / 2.15×19** | 1.60×21 / 2.15×19 Excel | 1.60×21 / 2.15×19 Excel | 1.6×21 / 1.85×19 DID | – | 1.6×21 / 1.85×19 DID |
| Rear tyre | **110/90-19** | 110/90-19 | 110/90-19 | 100/90-19 | 110/90-19 | 100/90-19 |
| Tyre pressure (maker) | **100 kPa** | 100 kPa | – | 100 kPa | – | – |
| Dyno, Dirt Rider Dynojet 250i, 2026 models, rear wheel | **39.5 hp @ 12 800; 18.4 lb-ft @ 10 000** | 41.8 hp @ 13 000; 19.7 lb-ft @ 9300 | – | 37.8 hp @ 12 000; 18.0 lb-ft @ 9500 (dyno test page; DR's spec page says 37.1 @ 12 100, 17.5 @ 9800) | 39.2 hp @ 12 700; 18.7 lb-ft @ 9100 | 40.8 hp @ 13 500; 18.8 lb-ft @ 9100 |
| Dyno, Dirt Bike / Pro Circuit, 2025 models | **41.62 @ 12 880; 19.49 @ 10 100** | 45.06 @ 13 470; 21.05 @ 9210 | – | 41.51 @ 12 010; 19.92 @ 9530 | 43.49 @ 12 470; 20.72 @ 9240 | 42.94 @ 13 340; 20.36 @ 9160 |

Cross-check sources:
- KTM 2026 owner's manual 250 SX-F / Factory Edition / XC-F, item 3240234en (copy: https://powaypowersports.com/cdn/shop/files/250SX-F-FACTORY-OWNERS.pdf), technical data chapter; KTM 2027 spec pages https://www.ktm.com/en-gr/models/motocross/4-stroke/2027-ktm-250-sx-f/technical-specifications.html and https://www.ktm.com/en-ca/models/motocross/4-stroke/2027-ktm-250-sx-ffactoryedition/technical-specifications.html ; Factory Edition details https://ultimatemotorcycling.com/2026/11/09/2027-ktm-sx-f-factory-editions-first-look/ and https://www.ktm.com/en-us/models/motocross/4-stroke/2027-ktm-250-sx-ffactoryedition.html
- KTM extra detail from the manual: shock installed length 456.3 mm, spring length 240 mm, preload 8 mm, gas 10 bar, static sag 35 mm, rider sag 105 mm; fork length 950 mm; idle 2250-2350 rpm; disc wear limits front 2.5 / rear 3.5 mm; tyre pressure 1.0 bar.
- Honda: Honda Japan 2027 release https://global.honda/jp/news/2026/2260619-crf250r.html ; Honda Italy 2027 press kit https://asset.moto.it/pricelist/moto/9e64ca8fc313ccfcf32475fe528195c1/press-kit.pdf ; 2026 Competition Handbook https://powaypowersports.com/cdn/shop/files/ml.remawmom.ak952626chen.pdf ; 2025 spec sheet https://hondanews.com/en-US/releases/release-70527d767f112a34ec2e42bfb5091338-2025-honda-crf250r-specifications . Honda extra detail: shock spring installed length 237.0 mm, one preload turn = 1.5 mm = 75 N; Honda's rake is printed three ways (27°33′, 28°24′, 27.5°).
- Kawasaki: https://www.kawasaki.co.uk/en/Motorcycles/Motocross-Enduro/KX250F_2027.html ; https://www.kawasaki.com.au/en-au/products/ProductSpecSheetPDF/2027-kx250f ; press release https://content2.kawasaki.com/ContentStorage/KMC/PressReleases/850/0afa7f39-bbbc-4c38-94bf-960a35f1d8b1.pdf ; tester baseline https://www.keeferinctesting.com/?p=29429
- Triumph (no OEM page could be read; all magazine): https://www.dirtrider.com/dirt-bikes/triumph-tf-250-x-technical-overview ; https://www.cyclenews.com/2025/07/article/new-2026-triumph-tf-250-x-specs/ ; https://www.motorcycle.com/specs/triumph/off-road/2027/tf/250-x/detail.html
- Dyno: Dirt Rider 2026 dyno tests https://www.dirtrider.com/tests/ktm-250-sx-f-dyno-test-2026/ , https://www.dirtrider.com/tests/honda-crf250r-dyno-test-2026/ , https://www.dirtrider.com/tests/kawasaki-kx250-dyno-test-2026/ , https://www.dirtrider.com/tests/triumph-tf-250-x-dyno-test-2026/ ; Dirt Bike 2025 https://dirtbikemagazine.com/250-motocross-bikes-on-the-dyno-the-wrap/ . Compare numbers only within one dyno.

---

## Gaps: what the 2027 manual does not print

The whole manual was read (specifications, periodic checks, chassis, engine, tuning
chapters). These are still open:

| # | Gap | Placeholder in this sheet | What could settle it |
|---|---|---|---|
| 1 | Absolute rev limit | 14 700 rpm `[typical, confirm]` | A 2027 dyno run to the limiter, or Yamaha's Power Tuner app |
| 2 | 2027 dyno curve | 2026 measured curve | First 2027 dyno test (Dirt Rider, MXA) |
| 3 | Valve head sizes, valve material, valve timing, exhaust lift | none (cross-check bikes only) | Aftermarket valve or cam makers (Kibblewhite, Hot Cams), a magazine teardown |
| 4 | Conrod length, piston mass, crank and flywheel inertia | none | Aftermarket rod makers; inertia needs measuring |
| 5 | Clutch disc-spring force | free height 4.59 mm only | Measuring, or a clutch maker's data |
| 6 | Fork spring new free length | 497 mm `[typical, confirm]` (limit 492.0 is `[manual]`) | Measuring a spring |
| 7 | Shock stroke, spring free length, gas pressure | 137 mm (Öhlins), 275 mm (2015), 980 kPa (2015) | KYB data or measuring a shock |
| 8 | Leverage curve and linkage pivot positions | connecting rod 142.0 mm (retailer) | Measuring a bike, or a tuner's published curve |
| 9 | Triple-clamp offset, steering lock, swingarm length, weight distribution, centre-of-mass height | 43° lock (2015) | Measuring a bike; offset from KYB / Yamaha clamp data |
| 10 | New disc and pad thickness (only limits are printed), spoke count and gauge, wheel masses | 36 spokes | Measuring; parts data |
| 11 | Petrol density | 0.74 kg/L | standard value; fine for a game |

Settled by the manual this round: rear wheel travel (295 mm), seat height (970 mm),
caster and trail, fork spring and oil (rate, options, volumes, level), shock spring
(rate, options, preload), shock length, all clicker standards, sag target, tyre
pressures, front brake bores, disc and pad limits, clutch plate count, idle speed,
ignition timing.

---

## Change log

- 2026-12-20 v1: bike chosen; section 1 from the 2027 official sheets.
- 2026-12-20 v2: rake 27.0° and trail 120 mm; seat height 970 mm. Every gear ratio
  with tooth counts, rear brake bores, clutch numbers, intake lift.
- 2026-12-20 v3: cross-check table; dry sump and 1.2 L oil new for 2027; older Yamaha
  family values added as `[typical, confirm]`.
- 2026-12-20 v4: dyno curve (2026 engine); parts catalogue confirms gears, 13/49,
  chain, rims and both spring rates (4.7 and 54 N/mm); linkage unchanged since 2025,
  rod 142.0 mm; rev limit working value 14 700 rpm.
- 2026-12-20 v5: **checked against the 2027 Owner's Service Manual** (LIT-11626-40-30),
  every manual-covered number now cites its page. Changes: **rear travel settled at
  295 mm** (Yamaha USA's 312 is wrong); **front caliper is 2 × 25.40 mm, not the
  2015 manual's 2 × 22.65 mm** (front hydraulic ratio 14.24, was 11.3); rear caliper
  22.65 mm (launch press said 22.7; rear ratio now 5.68); fork oil now Yamaha S1 216 +
  275 = 481 cm³ per leg (was the 2015 531-551); fork and shock spring options;
  standard clickers (fork 12/12 of 20; shock rebound 13 of 30, HSC 1 5/8 of 2 turns,
  LSC 8 of 20); shock preload 7.0 mm (378 N) and length 460.5 mm; race sag 90-100 mm;
  tyre pressure 100 kPa with a 60-120 kPa tuning range; clutch 8 friction + 9 steel
  plates and disc-spring height; piston, pin (17 mm), rings, valve stems and springs,
  cam journal and lobe limits; idle 1900-2100 rpm, ignition timing, oil and coolant
  volumes, generator output, brake lever position. The download steps for Alex are
  removed (done). No manual text, figures or images are copied into the repo.
