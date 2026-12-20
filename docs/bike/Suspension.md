# The suspension: fork and shock, built from their parts

*Phase 2, 2026-12-20. Code: `Source/BikeLab/Bike/Suspension/`. Benches: `python
Tools/BikeBench/bench.py --only Suspension suspoil shimstack forkspring forkdyno
airspring shockspring shockdyno cavitation damperheat` (9 benches, 62 checks, all
pass). The machine: `docs/bike/Reference250.md` (2027 YZ250F, numbers from the 2027
Owner's Service Manual, "OSM 2027"). Library rules: `docs/bike/README.md`.*

Alex asked for "full on engineering of suspension ... the internal components of the
suspension". This is that: the fork leg and the shock are built from the parts inside
them (springs, oil, holes, shim stacks, needles, a gas bladder, seals), each with the
physics of the real part, and the dyno sheet a suspension tuner would read falls out.
Nothing is a curve typed in by hand. Where the maker does not publish a number (the
shim stacks above all), the number is chosen from physics to produce the behaviour
that is published, tagged `[typical, confirm]`, and listed in section 13.

How to read it: each section says what the part physically is, the physics in one or
two equations, where the numbers come from, what the code does, and what the bench
measured.

| file | what is in it |
|---|---|
| `SuspensionOil.h/.cpp` | the oil (viscosity vs temperature), the one flow law every hole uses, the gas law |
| `ShimStack.h/.cpp` | thin-plate theory for one shim, the contact problem for a stack, the lift table |
| `DamperValve.h/.cpp` | a valve assembly: ports, stack, spring poppet (checks, high-speed adjuster), clicker needle |
| `Damper.h/.cpp` | cylinder + piston valve + base valve + reservoir: pressures, force, cavitation, the runtime tables |
| `SuspensionSprings.h/.cpp` | coil spring as drawn, air spring, trapped air in a fork leg, bump rubber, friction |
| `SuspensionThermal.h/.cpp` | how hot the oil gets |
| `ForkLeg.h/.cpp`, `ForkBench.cpp` | the KYB 48 mm SSS fork leg and the pair |
| `RearShock.h/.cpp`, `ShockBench.cpp` | the KYB shock |
| `SuspensionHeatBench.cpp`, `SuspensionBenchRef.h` | the 30-minute moto; the few whole-bike numbers the benches judge against |

Sign convention (README rule 5): travel 0 at full extension, positive compressing;
speed positive compressing; force positive pushing the two ends apart (holding the
bike up). So damping is positive in compression and negative in rebound.

---

## 1. The coil spring

**What it is.** A steel wire wound in a helix. Squeezing it twists the wire; the wire's
resistance to twisting is the spring. Its stiffness follows from four dimensions:

    k = G d^4 / (8 D^3 n)

G the steel's shear modulus, d the wire diameter, D the mean coil diameter, n the
number of coils that are free to twist (the end coils are flattened and ground, so
"active" is two fewer than the total). That is why a thicker wire or a smaller coil is
stiffer, and why a spring maker can hit any rate with a choice of coils.

**Numbers.** The manual gives the rate; the wire and coil diameters are not published,
so they are chosen and the coil count is *derived* so the drawn spring has exactly the
manual's rate. The wire is chosen thick enough that the twisting stress at full travel
stays inside what chrome-silicon spring steel allows.

| | fork (per leg) | shock |
|---|---|---|
| rate | 4.7 N/mm `[manual, OSM 2027 p.10-3]` (options 4.5-5.1) | 54 N/mm `[manual, OSM 2027 p.10-4]` (options 52-60) |
| free length | 497 mm `[typical, confirm]` (OSM 2027 prints only the 492.0 mm wear limit; 2015 OSM: 497 new) | 275 mm `[typical, confirm]` (2015 OSM) |
| preload at full extension | 5 mm `[typical, confirm]` | 7.0 mm `[manual, OSM 2027 p.3-32]` (1.5-18.0, 1.5 mm per turn) |
| wire / mean coil | 5.2 / 37.0 mm `[typical, confirm]` (OD 42.2, ID 31.8: fits a 45 mm tube over a 29 mm cartridge) | 11.8 / 75.3 mm (ID 63.5 `[catalogue]`, wire `[typical, confirm]`) |
| steel | Cr-Si (ASTM A401): G 77.2 GPa, Sut = 2005 MPa·mm^0.108 / d^0.108 (Shigley 10th ed. Tables 10-4, 10-5) | same |

**What the bench measured** (`forkspring`, `shockspring`):

| | fork | shock |
|---|---|---|
| active / total coils | 29.6 / 31.6 | 8.1 / 10.1 |
| pitch, solid length | 16.4 mm, 164.5 mm | 31.0 mm, 119.4 mm |
| coil-bind margin at full travel | 17.5 mm | 11.6 mm |
| wire stress at full travel / allowable (75 % Sut) | 0.95 | 0.97 |
| mass (moving with the end, one third of the active coils) | 0.61 kg (0.19 kg) | 2.05 kg (0.55 kg) |
| first surge (standing wave) frequency | 45 Hz | 91 Hz |

The rate rebuilt from the drawn coil is 4.7000 and 54.000 N/mm (checked). Past coil
bind the spring becomes a solid steel tube (the code switches to its stiffness), but
neither spring gets there inside its travel.

## 2. The oil

**What it is.** Light mineral oil. What matters is its viscosity (how much it resists
being sheared: it is what makes a small hole a damper at low speed) and how fast that
falls as it warms.

**Viscosity against temperature: ASTM D341 (Walther).** For mineral oils
`log10 log10(nu + 0.7) = A - B log10 T` (nu in cSt, T in kelvin) is a straight line, so
two published points fix it. OSM 2027 p.2-6 names Yamaha Suspension Oil S1 (sold as KYB
01): 15.6 cSt at 40 °C and 3.45 cSt at 100 °C `[catalogue, third-party chart; confirm on
a KYB sheet]`. Density 845 kg/m³ at 15 °C `[typical, confirm]`, expansion 7e-4 /K, specific
heat 1.95 kJ/(kg K) `[handbook]`.

| °C | -10 | 0 | 20 | 40 | 60 | 80 | 100 | 120 |
|---|---|---|---|---|---|---|---|---|
| cSt | 231 | 111 | 35.8 | 15.6 | 8.33 | 5.10 | 3.45 | 2.50 |

From 20 °C to 60 °C the oil is 4.4 times thinner (Schickhofer et al.'s damper-oil law
gives 4.6: checked within 15 %).

## 3. Oil through a hole: one law for everything

Every restriction in a damper (a port through the piston, a bleed hole, the gap round
a clicker's needle, the gap under a lifted shim, the clearance of the bottoming cone)
obeys the same thing: the pressure drop is a viscous loss plus an inertial loss,

    dp = Linear * Q + Quad * Q^2
    Linear = mu [ Po L / (2 Dh^2 A) + 1 / (2 delta^2 Dh A) ]     (friction along the passage + laminar entry)
    Quad   = rho / (2 Cd^2 A^2)                                     (the classical orifice)

A area, Dh hydraulic diameter (2 × the gap for a slot), L length along the flow,
Po = 64 for a round hole or 96 for a slot (Shah & London), delta = 0.2 (Merritt, laminar
orifices Cd = 0.2 √Re), Cd the discharge coefficient. At tiny flow the first term wins
(force proportional to speed, and to viscosity, so it fades when hot); at large flow
the second (force with speed squared, independent of viscosity). The bench checks both
limits on a 1 mm hole: Cd/(0.2√Re) = 1.0000 at Re = 4e-5, Cd = 0.6109 at Re = 2e4
(the sharp-edge value pi/(pi+2) = 0.611).

Discharge coefficients are from the only published measured motocross-type shock
model, Schickhofer et al. 2023 (arXiv 2312.17175): port entry 0.5 compression / 0.34
rebound, curtain under the shims 0.7 / 0.5, bleeds 0.6 `[paper]`.

## 4. The shim stack

**What it is.** A stack of thin steel washers ("shims", 0.10-0.25 mm thick), clamped
at the centre over the ports of a piston. Oil pushed through the ports presses on the
first shim (the "face"); the stack bends open like a lid lifting at its rim and the oil
escapes through the ring-shaped gap ("curtain") between the shim and the port's seat.
More pressure, more lift, more flow: so damping force rises fast at first and then
flattens (digressive). Everything a tuner changes is a dimension:

- **Thickness.** Bending stiffness goes as t³: one 0.20 mm shim is as stiff as eight
  0.10s. Shims of the same diameter lying on each other just add (two 0.10s = twice one).
- **Diameter / taper.** Smaller shims behind the face back it up near the clamp only.
- **Crossover.** A small shim between the face and the rest leaves a gap; the face
  bends freely until the gap closes, then the whole stack works: two-stage damping.
- **Preload / float.** If the seat stands proud of the clamp (a dished piston or a ring
  shim) the stack is bent back at rest and nothing flows until the pressure overcomes
  it. A negative offset (float) leaves a gap open at rest.

**Physics.** Each shim is a thin annular plate (Kirchhoff plate theory, the same model
Roark's "annular plate, inner edge fixed, outer edge free" tables tabulate): clamped at
the clamp radius b, free at its edge a, stiffness D = E t³ / (12 (1 - nu²)) with shim
steel E = 210 GPa, nu = 0.305 (Schickhofer et al.). With psi = (1/r)(r w')',

    psi'(r) = - (1 / (D r)) * integral_r^a q(s) s ds        (shear from the load outside r)
    w(b) = 0, w'(b) = 0  (clamped);  M_r(a) = 0 -> psi(a) = (1 - nu) w'(a) / a  (free edge)

The code integrates this exactly for a ring force or a pressure band (the load
"potential" is in closed form, then two trapezoid integrals). Shims of the same diameter
in a row are merged (their D's add; exact, because they bend to the same shape). Shims of
different diameters touch at rings: at every shim's edge and at six interior rings, each
pair of neighbours (with the thickness of any smaller shims between them as the initial
gap). The stack is then a small contact problem (gaps >= 0, ring forces >= 0, one or the
other zero), solved exactly by an active-set method at 320 pressures to give the lift
table. The face shim's clamp bending stress is reported so a stack can be checked against
yielding.

**Bench `shimstack`** (12 checks):

| check | result |
|---|---|
| plate solver vs the closed-form Kirchhoff solution (44 mm × 0.20 mm shim, 22 mm clamp, 10 N at the edge) | 0.251323 mm both |
| narrow ring vs a cantilever strip | 1.005 |
| reciprocity w(15 mm \| load at 20) = w(20 \| 15) | 1.000000 |
| pressure band = sum of 400 rings | 1.0000 |
| two 0.10 shims vs one / one 0.20 vs one 0.10 | ×2.000 / ×8.000 stiffer |
| 44 + 43.99 mm vs 44 + 44 mm (the contact rings) | 1.00003 |
| taper 44/42/40/38/36 × 0.15 vs the 44 alone | 4.84× (five equal would be 5) |
| crossover (2 × 44×0.10, 30×0.10, 42/38/34×0.20): stiffness after the gap closes / before | 3.6× (the knee at 0.125 mm lift, 22 kPa) |
| 0.10 mm preload: cracks at 16.9 kPa = the pressure that lifts the flat stack 0.10 mm | 1.000 |

Limits: linear plate theory (no stiffening from stretching at lifts of several shim
thicknesses), contact at rings, axisymmetric pressure (the port windows are spread round
the circle as a "window fraction").

## 5. Valves and clickers

**A valve assembly** (`FValve`) is, for each direction of flow, in parallel:

- the **stack path**: the ports through the piston in series with the curtain under the
  stack (lift from section 4);
- a **poppet path**: a plate or poppet held by a spring over its own passage. This one
  part is a check valve (light spring: lets oil back with almost no resistance), the
  leaf-spring compression check of a KYB mid valve, and the high-speed compression
  adjuster of a KYB shock (a stiff spring whose preload the adjuster screw sets);
- and in both directions a **bleed**: a fixed hole plus the clicker's needle.

The pressure for a given flow is the solution of `bleed + stack + poppet = flow`, where
each path is itself "ports in series with a curtain whose opening depends on the
pressure across it". Both are monotone, solved by bracketed root finding (Illinois).

**What a clicker actually changes.** A clicker is a screw with a tapered needle on its
end, sitting in a small hole (the jet). Each click backs the needle out by
pitch / clicks-per-turn; the oil then flows through the ring-shaped gap between the cone
and the jet's edge, area `pi z sin(a) (d - z sin(a) cos(a))` (z needle travel, a cone
half-angle, d jet diameter; capped at the jet's own area). This bleed is in parallel
with the whole valve, so it only matters while the flow is small enough that the bleed
can carry it: **a clicker is a low-speed adjuster**. At landing speeds the stacks carry
90 % of the flow and the clicker hardly changes anything. The benches show exactly that
(section 7 and 8). Clicks are counted out from fully in, as the manual counts them; the
ranges and standard positions are the manual's.

| clicker | range, standard | needle `[typical, confirm]` |
|---|---|---|
| fork rebound (in the damper rod, bypasses the mid valve) | 0-20, 12 out `[manual, OSM 2027 p.2-6, 3-30]` | jet 2.8 mm, 12° half-angle, 0.5 mm pitch, 4 clicks/turn |
| fork compression (bypasses the base valve) | 0-20, 12 out `[manual]` | jet 2.0 mm, same needle |
| shock rebound (in the shaft) | 0-30, 13 out `[manual, OSM 2027 p.2-6, 3-32]` | jet 3.0 mm, 8°, 0.5 mm, 4/turn |
| shock low-speed compression (reservoir) | 0-20, 8 out `[manual, OSM 2027 p.2-7, 3-33]` | jet 1.2 mm, 6°, 0.75 mm, 4/turn |
| shock high-speed compression | 0-2 turns, 1 5/8 out `[manual]` | poppet spring 80 N/mm, 1.0 mm pitch, 100 N preload fully out |

## 6. The damper: cylinder, piston, base valve, reservoir

One model serves the fork cartridge and the shock. A piston on a rod moves in a
cylinder full of oil. Compressing at speed v:

- the piston sweeps `(A_piston - A_rod) v` of oil through its own valve (P);
- the rod, entering, takes up `A_rod v` more, which must leave through the **base
  valve** (B) into the reservoir (the shock's nitrogen bladder; the fork cartridge's
  spring-loaded compensator piston, KYB's "pressure spring").

So the pressures stack up from the reservoir: compressing, the compression chamber
sits at `p_c = p_res + dp_B` and the rod side at `p_r = p_c - dp_P`; rebounding,
`p_c = p_res - dp_B` (the rod's volume is drawn back through B's check valve) and
`p_r = p_c + dp_P`. The force on the rod:

    F = (p_c - p_r)(A_piston - A_rod) + (p_c - p_outside) A_rod
      = dp_P (A_piston - A_rod) + dp_B A_rod   +   (p_res - p_outside) A_rod
        \___________ damping ____________/          \__ the "gas force" __/

**Why a base valve's adjusters are subtle.** The base valve's pressure only acts on the
rod's area (16 mm shaft: 2.0 cm², against the 50 mm piston's 17.6 cm² of annulus). To
change the force by 500 N it must change its pressure by 2.5 MPa. That is why the shock's
base valve runs at 1-1.5 MPa through most of the speed range (section 8) and why the HSC
adjuster moves the high-speed force by only about 9 %.

**Cavitation.** Oil cannot be pulled apart. If the rod side would drop below about 1 atm
absolute, the air dissolved in the oil starts coming out (oil bled at atmospheric
pressure is saturated at 1 atm); near zero absolute the oil column breaks. Then that
chamber fills with gas and foam instead of pushing, and the damping from that side is
lost until it re-collapses. The reservoir's pressure is what prevents it: it lifts the
whole oil column, and the base valve adds its drop on top. That is the nitrogen's
real job, more than the small push on the shaft. The code holds the low side at the
vapour pressure and, if it is the rod side in compression, re-solves how the flow
splits: the extra swept oil leaves through the base valve and raises p_c. That
per-step model matches a split solved on the full valve models to 0.02 % up to 3 m/s
(bench `cavitation`).

**Runtime tables.** At derive time each valve's pressure drop is solved against shaft
speed (96 speeds, dense at low speed, 0-10 m/s, v² beyond) and oil temperature
(17 temperatures, -20 to 140 °C), compression and rebound, for the current clicker
settings. Per step: interpolate linearly in speed and as a local power of viscosity in
temperature (exact for both the viscous and the inertial losses). Worst error against
the full solve, anywhere between nodes: 0.14 % (fork), 0.22 % (shock).

## 7. The fork leg (KYB 48 mm SSS)

**What it is.** An inverted fork: the 48 mm inner tube carries the axle and slides up
into the outer tube in the clamps. Each leg holds the full set (OSM 2027 p.2-6, 4-46):

1. the coil spring (section 1);
2. **the air above the oil.** The leg is sealed. Pushing the inner tube in shrinks the
   leg's inside volume by the tube's area times the travel, so the air above the
   outer-chamber oil is compressed: a second spring that is soft at first and very
   stiff at the end (gas law, `p = p0 (V0/V)^n`, n = 1.3 between isothermal 1.0 and
   adiabatic 1.4 `[typical, confirm]`). **Why oil height changes bottoming:** more oil
   leaves less air, and the same 561 cm³ swept out of a smaller air volume is a much
   bigger squeeze. The 275 cm³ standard leaves 805 cm³ of air at full extension; the
   manual's range is 260-365 cm³ `[manual, OSM 2027 p.4-55]`.
3. **the damping cartridge**, closed, with its own oil: the 25 mm mid valve on the
   damper rod (rebound stack; compression check plate on a leaf spring, KYB since
   2018; the rebound needle in the hollow rod) and the base valve (compression stack,
   rebound check, the compression needle). The rod's volume goes into a compensator
   piston pushed by the "pressure spring" (22 N/mm `[catalogue, Factory Connection 2025
   YZ450F]`), which also gives the cartridge a small static push on the rod (38 N at
   full extension rising to 244 N at full travel);
4. **the top-out spring** inside the cartridge, which cushions full extension;
5. **the oil lock** (hydraulic bottoming cone), last 35 mm: a collar enters a cup at the
   axle and the trapped oil escapes through a tapering 0.8 → 0.1 mm ring gap. Same flow
   law as everything else, so it is speed-sensitive and position-sensitive;
6. **friction**: seal drag (30 N breakaway, 22 N sliding, a Stribeck curve between) and
   bushing friction mu = 0.05 times the bushing loads that a sideways push at the axle
   makes through the bushing overlap (the fork "binds" under braking). All `[typical,
   confirm]`.

**The damper's fill level is not the air spring.** OSM 2027 p.4-50 fills the cartridge
to 145-148 mm below its top; screwing in the base valve then pushes ~10 cm³ out. That
level's job is a cartridge with no air in it (air there would be a soft spring in series
with the valves: a mushy fork). The 3 mm range is 1.5 cm³ in a 25 mm cartridge; even if
all of it stayed in, it would change the leg's force by 8 N. The outer chamber's oil
sets the air spring.

**Bench `forkspring`** (9 checks), per leg, 20 °C, standard oil:

| travel mm | 0 | 62 | 124 | 186 | 248 | 279 | 310 |
|---|---|---|---|---|---|---|---|
| coil N | 24 | 315 | 606 | 898 | 1189 | 1335 | 1481 |
| trapped air N | 0 | 40 | 97 | 187 | 346 | 478 | 682 |
| cartridge static N | 38 | 79 | 120 | 162 | 203 | 223 | 244 |
| top-out N | -120 | 0 | 0 | 0 | 0 | 0 | 0 |
| **leg total N** | -58 | 434 | 824 | 1247 | 1738 | 2036 | 2406 |

| outer-chamber oil | air at top-out | air spring at 250 / 280 / 300 / 310 mm |
|---|---|---|
| 260 cm³ (manual min) | 820 cm³ | 337 / 457 / 568 / 637 N |
| 275 cm³ (standard) | 805 cm³ | 353 / 483 / 605 / 682 N |
| 365 cm³ (manual max) | 715 cm³ | 491 / 728 / 984 / 1166 N |

Checked: at the manual's maximum oil, 154 cm³ of air is left at full travel (the leg
does not lock); max/min oil force at 310 mm 1.83×. The polytropic index matters: n = 1.0
gives 421 N at 310 mm, n = 1.4 gives 792 N. Warm oil swells and the air warms: at 60 °C
the air spring at 300 mm is 748 N against 605 N cold. With the rider aboard (844 N on the
front axle, 752 N of it along the fork at 27° rake), the pair sinks 53 mm, 17 % of travel.

**Bench `forkdyno`** (8 checks). Damping force per leg, oil at 20 °C, N:

| v m/s | C 0 (hard) | C 12 (std) | C 20 (soft) | R 0 | R 12 (std) | R 20 |
|---|---|---|---|---|---|---|
| 0.05 | 72 | 36 | 15 | 102 | 36 | 15 |
| 0.1 | 81 | 49 | 39 | 133 | 79 | 47 |
| 0.2 | 95 | 72 | 56 | 186 | 131 | 103 |
| 0.5 | 125 | 109 | 100 | 372 | 272 | 226 |
| 1.0 | 175 | 159 | 150 | 703 | 552 | 483 |
| 2.0 | 298 | 274 | 261 | 1474 | 1197 | 1071 |
| 3.0 | 458 | 422 | 403 | 2450 | 2000 | 1801 |
| 4.0 | 703 | 637 | 604 | 3650 | 2985 | 2693 |
| 5.0 | 1024 | 927 | 878 | 5067 | 4141 | 3739 |

Inside at standard clickers: at 1 m/s the base valve sits at 620 kPa with its stack
lifted 0.11 mm and 29 % of the flow through the needle; the mid-valve rebound stack at
1.49 MPa, lifted 0.31 mm. Against the targets (reference bike: 75 kg sprung on the
front, 12.2 N/mm pair rate at sag): rebound damping ratio at 0.2 m/s **0.68**
(Restackor: ~0.7), compression 0.37; the pair's compression at 0.25 m/s is 27 % of the
front load (Restackor: below the bike's weight, so the fork settles); compression at
5 m/s is 0.58 × the spring force at 75 % travel (Restackor: roughly matching above
~5 m/s); clickers change low-speed compression 2.1× and landing-speed compression only
1.16×. Peak shim stress 1566 MPa (mid-valve rebound stack at 3.4 m/s, the fastest the
spring can drive the leg out against the rebound damping).

## 8. The shock (KYB, 50 mm bore, 16 mm shaft)

**What it is.** The same damper (section 6) with a coil spring round the outside, a
remote reservoir holding a nitrogen bladder, and a bump rubber on the shaft:

- 50 mm bore, 16 mm shaft `[catalogue, Teknik]` (the 18 mm "SX" shaft is an upgrade);
  eye to eye 460.5 mm `[manual, OSM 2027 p.10-4]`; stroke 137 mm `[typical, confirm]`
  (not in the OSM; the Öhlins unit built to these mounts);
- nitrogen 980 kPa `[typical, confirm]` (not in OSM 2027; 2015 OSM; a tuning database
  says 142 psi for 2025-26) in 120 cm³ `[typical, confirm]`: 197 N of push at full
  extension (= pressure × shaft area, checked), 285 N at full stroke;
- bump rubber, Shore 80A, 42/17 mm × 25 mm, touching 12 mm before the end `[typical,
  confirm]`. Rubber's stiffness from its hardness (Gent 1958: 80A → 9.4 MPa) and its
  large-strain curve as a neo-Hookean solid bulging freely (Treloar): 2.1 / 5.4 /
  11.5 kN at 4 / 8 / 12 mm squash;
- main piston: compression stack (44 mm face, a 32 mm crossover, a 0.20 mm high-speed
  stage) and rebound stack (40 mm face, a 28 mm crossover), the rebound needle in the
  shaft; reservoir base valve: a lightly preloaded stack, the high-speed poppet in
  parallel, the low-speed needle, a return check.

**Bench `shockspring`** (6 checks): static force (spring + gas) 575 N at full
extension, 1883 N at 24 mm, 3847 N at 60 mm, 7129 N at 120 mm. Sag: with one mean link
ratio (137 / 295 = 0.464) the rider's 990 N sinks the shock 28.6 mm = 62 mm at the wheel,
below the manual's 90-100 mm race sag. That is expected and not checked: a rising-rate
link moves the wheel more per mm of shock near the top, where sag sits. The chassis's
`sag` bench does it with the real linkage.

**Bench `shockdyno`** (10 checks). Damping force at the shaft, oil at 20 °C, N (wheel
speed through the mean ratio):

| shaft m/s | wheel | LSC 0 | LSC 8 (std) | LSC 20 | HSC 0 | HSC 2 | R 0 | R 13 (std) | R 30 |
|---|---|---|---|---|---|---|---|---|---|
| 0.02 | 0.04 | 279 | 171 | 137 | 171 | 171 | 426 | 335 | 171 |
| 0.05 | 0.11 | 363 | 310 | 217 | 310 | 310 | 602 | 523 | 418 |
| 0.1 | 0.22 | 504 | 474 | 404 | 474 | 474 | 924 | 797 | 657 |
| 0.2 | 0.43 | 739 | 723 | 690 | 723 | 689 | 1553 | 1399 | 1220 |
| 0.5 | 1.08 | 1288 | 1287 | 1286 | 1344 | 1238 | 3189 | 2987 | 2757 |
| 1.0 | 2.15 | 2147 | 2146 | 2144 | 2296 | 2097 | 5751 | 5472 | 5163 |
| 2.0 | 4.31 | 3973 | 3971 | 3969 | 4175 | 3926 | 11410 | 10933 | 10422 |

Against the targets (85 kg sprung on the rear, wheel rate 11.8 N/mm at sag): rebound
damping ratio at 0.25 m/s wheel **0.84**, compression 0.48; low-speed compression at the
wheel 25 % of the rear load; compression at 5 m/s wheel 0.75 × the spring force at 75 %
stroke; LSC changes force 1.67× at 0.05 m/s and 0.1 % at 1.5 m/s; HSC changes it 9 % at
1.5 m/s and nothing at 0.05 m/s. Peak shim stress 1552 MPa (rebound at 1.5 m/s).

**Bench `cavitation`.** Pressure on the shaft side of the piston, compressing (kPa
absolute; negative means the oil would be in tension, so it breaks):

| shaft m/s | 0 bar charge | 3 bar | 6 bar | 9.8 bar (std) | 14 bar |
|---|---|---|---|---|---|
| 0.5 | 724 | 1076 | 1427 | 1872 | 2364 |
| 1.0 | 286 | 638 | 989 | 1435 | 1927 |
| 1.5 | -160 | 191 | 543 | 988 | 1480 |
| 2.0 | -628 | -277 | 75 | 520 | 1012 |
| 2.5 | -1128 | -777 | -425 | 20 | 512 |
| 3.0 | -1668 | -1316 | -965 | -520 | -28 |

At the standard charge gas starts coming out of the oil at 2.5 m/s at the shaft
(5.4 m/s at the wheel), just beyond the 3.8-4.6 m/s landing zone; through the landing
zone the rod side stays at 503 kPa (checked). A flat reservoir cavitates from 1.5 m/s.
The force with no charge, cavitating: per-step model 2913 / 3550 / 5055 N at 1.5 / 2 /
3 m/s against 2913 / 3550 / 5054 N from the split solved on the full valves.

## 9. Heat: fade through a moto

**Model.** Every joule of damping (and seal and oil-lock) work becomes heat in the unit.
Oil plus the metal in contact with it is one heat capacity (fork leg 2709 J/K: 481 cm³
of oil, 1.3 kg aluminium, 1.8 kg steel; shock 1715 J/K: 380 cm³, 0.9 kg, 0.7 kg; masses
`[typical, confirm]`). It loses heat from its outside: forced convection from the
airflow across a cylinder (Churchill-Bernstein), natural convection when stopped
(Churchill-Chu), combined as Nu³ = Nu_F³ + Nu_N³, plus radiation (anodised aluminium
emissivity 0.82); Incropera's textbook values for air and metals. The fork is in the
full airflow; the shock gets a third of it `[typical, confirm]`. `Step` advances the
temperature exactly for a linearised loss, so any step size is stable.

**Bench `damperheat`** (7 checks). The per-substep API (RK4 stage weights, `Step` once
per 960 Hz substep) and the period-averaged heat agree to 0.05 %. A 30-minute moto on
a test drive (fork 100 ± 50 mm at 1.5 Hz plus ± 8 mm at 8 Hz; shock 45 ± 20 mm and
± 4 mm; 12 m/s; 25 °C: `[typical, confirm]`, it sets the heat):

| min | fork °C | fork W | fork C/R at 0.3 m/s N | shock °C | shock W | shock C/R at 0.3 m/s N |
|---|---|---|---|---|---|---|
| 0 | 25.0 | 79 | 84 / 171 | 25.0 | 190 | 913 / 1935 |
| 10 | 34.8 | 77 | 79 / 164 | 70.9 | 176 | 821 / 1855 |
| 20 | 37.4 | 77 | 78 / 163 | 92.3 | 173 | 803 / 1838 |
| 30 | 38.2 | 77 | 78 / 163 | 102.2 | 172 | 797 / 1831 |

The fork leg rises 13 K, the shock 77 K (it works harder per cm³ of oil and sees little
air). Fade at 0.3 m/s after 30 minutes: fork compression -7 %, rebound -5 %; shock
compression -13 %, rebound -5 %. The fade is mostly a low-speed effect, because only the
viscous part of each loss depends on viscosity. Tripling the viscosity raises the shock's
compression at 0.1 m/s by 28 % (Restackor measured +42 % for a 5 wt → 15 wt swap on its
damper). The shock at 102 °C is near the top of the plausible range and depends on the
test drive.

## 10. The air spring (WP AER and the air forks of the class)

The reference 250 has coils, but half the class runs air, so the model exists
(`FAirSpringSpec`, bench `airspring`, 3 checks): an air piston on a shaft, a main chamber
above it pushing the leg out, a **negative chamber** below it pulling it in, and a
**balance port** near full extension that connects them, so after setting the pressure
both hold the same at full extension. Past the port each chamber follows its own
polytrope. A WP AER-style example at 10.5 bar `[typical, confirm chambers]`: 211 N at full
extension (= charge × shaft area, checked; without the negative chamber it would start
at a 1191 N step), 1385 N at 100 mm, 2220 at 200, 3934 at 310. The gas pressure goes
with absolute temperature (checked): MXA's report of ~6 psi gained in a race is this
charge 11 K warmer.

## 11. What the chassis and the multibody call

Everything is in `namespace DaBike::Suspension`. Build once, then call per step.

```cpp
FFork Fork;  Fork.Derive();               // both legs, standard clickers (OSM 2027)
FRearShock Shock;  Shock.Derive();
Fork.SetClickers(CompressionClicksOut, ReboundClicksOut);          // ~0.1 s, rebuilds tables
Shock.SetClickers(ReboundClicksOut, LowSpeedCompClicksOut, HighSpeedCompTurnsOut);

FForkState Fs;  FRearShockState Ss;       // slow state: oil temperature only
FForkForce Ff = Fork.Force(Fs, TravelM, VelocityMs, SideLoadN);   // pure
FRearShockForce Fsh = Shock.Force(Ss, StrokeM, StrokeSpeedMs);    // pure
Fork.Step(Fs, LeftPowerW, RightPowerW, AmbientK, RoadSpeedMs, Dt); // once per substep
Shock.Step(Ss, PowerW, AmbientK, RoadSpeedMs, Dt);
```

- `Force` is **pure** (README rule 8): it reads its arguments and the State and changes
  nothing, so RK4 can call it four times at trial states. Travel and velocity are the
  multibody's degrees of freedom. There is no stick state: friction is a regularised
  Stribeck law (the regularisation speed, 0.5 mm/s, is a numerical parameter in
  `FFrictionSpec`, not physics). The gas pressures are functions of travel and
  temperature, so nothing else needs integrating.
- `Step` takes the stage-weighted average of `DampingPowerW` from the force calls
  (damping + oil lock + friction heat) and advances the oil temperature.
- The fork returns both legs (`FForkForce::Left/Right`, each an `FForkLegForce`) and
  `TotalN`. `SideLoadN` is the force across the fork at the axle (braking, landing); it
  loads the bushings. Each breakdown has spring, air (fork) or gas (shock), cartridge
  static, top-out, damping, oil lock, bump rubber, friction, hard stop, total, plus the
  air/gas pressure, cavitation flag and margin, coil-bind flag and heat.
- For the chassis's sag bench (`std::function<double(double)>`):
  `[&](double X) { return Shock.Force(Ss, X, 0.0).TotalN; }` and
  `[&](double X) { return Fork.Force(Fs, X, 0.0).TotalN; }` (the pair, along the fork axis).
- Hard stops: past either end the force becomes the steel's axial stiffness
  (`HardStopN`; fork 74 MN/m from the inner tube, shock 126 MN/m from the shaft). The multibody may prefer a constraint.
- Cost on this machine: `Force` 0.3-0.6 µs per call (fork leg or shock), 5-10 µs in the
  rare step where the shock cavitates. `Derive` 0.2 s (fork) and 0.5 s (shock, its big
  stacks' lift tables); `SetClickers` about 0.1 s. A clicker change belongs in the
  pits or a menu, not mid-step.

## 12. The valving: what is real and what is designed

No stock shim stack for this fork or shock is published anywhere I could reach (forum
threads behind a paywall, no KYB data, no dyno sheet). What is real: the piston and rod
sizes, the clicker ranges and standard positions, the spring rates and preload, the oil,
the oil volumes. What follows the published shape: the shock's stacks follow the only
complete measured motocross 50 mm stack in print (Schickhofer et al. 2023: 22 mm and
23 mm clamps, a 16 mm × 0.10 crossover), resized to the 44 mm compression / 40 mm rebound
faces tuners report for the KYB YZ shock. The fork's follow tuners' reports (base face
32 mm tapering to a ~15 mm clamp, mid-valve rebound face 21 × 0.11, a leaf-spring mid
check). What is designed: every port size, seat, shim count and thickness, needle and
spring, chosen so that with the **manual's standard clicker positions** the dyno lands in
Restackor's zones (rebound damping ratio about 0.7, compression lower, low-speed force
below the bike's weight, high-speed damping comparable to the spring force) and no shim is
bent past the yield of shim steel. They are all `[typical, confirm]`. When a real stack
list or a dyno sheet turns up, it replaces the spec and the benches show what changes.

## 13. To confirm

Most important first.

1. **The stock shim stacks** (fork base, fork mid, shock piston both ways, shock base) and
   the **port geometry** (port count and size, seat diameters, clamp diameters). Every
   damping number depends on them. Source: a stock unit taken apart and measured, the
   Yamaha "technical touch" sheet, or a tuner's stock-valving card.
2. **A dyno sheet** of a stock 2025-27 KYB fork leg and shock (force vs speed at standard
   clickers). The single best check of the whole valve model.
3. **Clicker needle geometry**: jet diameters, cone angle, thread pitch, clicks per turn.
   These set how much each click changes.
4. **Shock stroke** (137 mm, the Öhlins replacement), **gas pressure** (980 kPa, 2015),
   **reservoir gas volume** (120 cm³) and **bump rubber** (size, hardness, contact point).
5. **Fork:** spring free length (497 mm), spring wire and coil diameters, spring preload
   (5 mm), the leg's sealed free volume (1080 cm³, which with the oil sets the air
   spring), compensator piston diameter and preload, top-out spring, oil-lock
   dimensions, bushing overlap and axle distance, rod diameter (12.5 mm).
6. **Oil data**: a KYB 01 / Yamaha S1 data sheet (the 15.6 / 3.45 cSt points are from a
   third-party chart), density.
7. **Friction**: fork seal breakaway and sliding drag per leg, bushing coefficient.
8. **Heat**: thermal masses, the shock's share of airflow, and above all a measured oil
   temperature after a moto (an infrared thermometer on the shock body and fork tube)
   to replace the test drive's plausibility ranges.
9. **The polytropic index** of the fork air (1.3): a measured force at full travel with a
   known oil volume settles it.
10. The bench reference masses (`SuspensionBenchRef.h`: 80 kg rider, 46 % front, unsprung
    11 / 16 kg) belong to the chassis; when its numbers settle, the damping ratios
    quoted here move with them.

Model limits worth knowing: linear plate theory for shims; quasi-static valves (no
shim inertia or flow-force lag, fine below ~100 Hz); cavitation without memory (the
void that forms is not carried into the next stroke: a slow state to add if lost
motion after cavitation is ever wanted); one lumped temperature per unit (the cartridge
oil really runs hotter than the outer oil).

## Sources

- Yamaha 2027 YZ250F Owner's Service Manual, via `docs/bike/Reference250.md` (pages cited
  inline); 2024 and 2015 OSMs for carried-over values.
- Schickhofer et al. (2023), arXiv 2312.17175, a validated physical model of a motocross /
  racing monotube damper (stacks, Cd values, shim E and nu, seal friction, oil law).
- Restackor (restackor.com): damping zones and ratios, shim stiffness ∝ t³, oil-weight
  effect, landing speeds (as quoted in BikeEngineering.md 3.4 and the research notes).
- Merritt, H. E. (1967), Hydraulic Control Systems (orifice flow, laminar Cd, conical seats).
- Shah, R. K. & London, A. L. (1978), Laminar Flow Forced Convection in Ducts (Poiseuille numbers).
- Roark's Formulas for Stress and Strain (annular plates, inner edge fixed, outer free) and
  Timoshenko & Woinowsky-Krieger, Theory of Plates and Shells (axisymmetric plate equations).
- Budynas & Nisbett, Shigley's Mechanical Engineering Design, 10th ed., ch. 10 (springs).
- ASTM D341 (viscosity-temperature charts for petroleum products).
- Gent, A. N. (1958), "On the relation between indentation hardness and Young's modulus";
  Treloar, The Physics of Rubber Elasticity.
- Incropera, DeWitt et al., Fundamentals of Heat and Mass Transfer, 6th ed. (Churchill-Bernstein,
  Churchill-Chu, property tables).
- Totten (ed.), Handbook of Hydraulic Fluid Technology (dissolved air, gas release).
- Factory Connection, 2025 YZ450F R&D notes (fork pressure spring 22 N/mm); Teknik Motorsport
  (50 mm bore, 16 mm shaft, 142 psi); Dirt Rider 2018 Yamaha models (25 mm fork piston, leaf
  spring mid valve); Motocross Action (air fork pressure gain in a race); Fox (shock cooler claim).
