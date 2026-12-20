# Wheels, tyres and brakes

*Phase 2, 2026-12-20. Code: `Source/BikeLab/Bike/Wheel/`, namespace `DaBike::Wheel`.
Benches: `python Tools/BikeBench/bench.py --only Wheel spokes tyre wheelmass brakes brakeheat`
(53 checks, all pass; about 3 s). The machine: the 2027 Yamaha YZ250F (`Reference250.md`).*

This is the wheel built the way the dirt was built: every part is a real part with
real dimensions, and what it does comes from its physics. It covers the spoked wheel as
a structure, the tyre as a structure (its size, its round crown, its spring, its mass),
the whole wheel's mass and spin, and the hydraulic disc brakes and their heat.

What it does **not** cover: the tyre against the dirt. Sinkage, traction, ruts, roost,
the climb-or-shove rule and mud pick-up stay in the dirt code (`DirtWheel`, `DirtMud`,
`docs/SoilPhysics.md` 6). This library hands that code the tyre's shape and spring as
plain numbers, and takes back what the dirt puts on the tyre (mud) as plain numbers.

| file | what is in it |
|---|---|
| `SpokedWheel.h/.cpp` | rim section, spokes, hub flanges, the 3D frame model of the prestressed wheel, the spoke-tension table; bench `spokes` |
| `Tyre.h/.cpp` | tyre size, crown ("the roundness"), lean geometry, carcass spring and damper, mass layout; bench `tyre` |
| `WheelAssembly.h/.cpp` | one whole wheel: part-by-part mass and inertia, bearings, gyroscope, mud; bench `wheelmass` |
| `Brake.h/.cpp` | lever to torque, pad friction against temperature, disc and caliper heat; benches `brakes`, `brakeheat` |
| `WheelMath.h/.cpp` | a 3-vector and a dense Cholesky solver (the frame model needs one) |

Tags on every number, as in `Reference250.md`: `[manual]`, `[catalogue]`, `[measured]`,
`[derived]`, `[launch briefing]`, `[typical, confirm]`. Every `[typical, confirm]` that
matters is in section 9.

---

## 1. The reference wheels

| | front | rear | tag / source |
|---|---|---|---|
| tyre | 80/100-21 51M Dunlop Geomax MX33F, tube type | 110/90-19 62M Dunlop Geomax MX33 | `[manual, OSM 2027 p. 2-5]` |
| rim | 21 × 1.60, aluminium | 19 × 2.15, aluminium | `[manual, OSM 2027 p. 2-5]`; CAT27 94416-21059-00, 94421-19036-00 |
| bead seat diameter | 533.4 mm | 482.6 mm | `[catalogue]` ETRTO codes 21 and 19 (× 25.4 mm) |
| spokes | 36, 3.76 mm (9 gauge) | 36, 4.19 mm (0.165 in) | count `[typical, confirm]` Reference250 6; gauges `[catalogue]` Buchanan's OEM-replacement kits |
| nipple torque | 2.5 N·m | 2.5 N·m | `[manual]` YZ450F 2021 OSM p.59, 2016 YZ250F OSM p.57 |
| bearings | 2 | 3 | count `[manual]` YZ450F 2021 OSM; designations `[typical, confirm]` |
| brake disc | Ø 270 × 3.0 mm | Ø 220 × 4.0 mm | diameters `[manual]`; wear limits 2.5 / 3.5 mm `[manual, OSM 2027 p. 2-5]`; new thickness `[typical, confirm]` (2015/2016 OSM) |
| caliper | floating, 2 × 25.40 mm | 1 × 22.65 mm | `[manual, OSM 2027 p. 2-5]` |
| master cylinder | 9.52 mm | 9.5 mm | `[manual, OSM 2027 p. 2-5]` |
| pressure | 100 kPa (15 psi) | 100 kPa | `[manual, OSM 2027 p. 2-5]`; tuning 60-80 kPa mud/sand, 100-120 hard ground `[manual, OSM 2027 p. 10-1]`; the dirt tests run 90 / 83 kPa (SP6b) |
| static load | 880 N (48 %) | 954 N (52 %) | 107 kg bike `[manual]` + 80 kg rider; split `[typical, confirm]` as SP6b |

---

## 2. Why spokes are pulled tight

A spoke is a steel wire. A wire can pull but it cannot push: put it in compression
and it just bends. So how does a wheel stand on wires?

Every spoke is tightened, before the wheel ever touches the ground, to about 3 kN
(the weight of 300 kg hanging on one 4 mm wire). Thirty-six of them all pull the rim
inward; the rim, a ring, resists that by carrying **hoop compression**, like the
stones of an arch. The wheel is a **prestressed structure**.

Now stand the bike on it. The ground pushes the bottom of the rim up toward the hub.
The spokes at the bottom get a little shorter, so they **lose** some of their tension.
That loss is what holds the bike up: the bottom spokes pull down on the hub a bit less
than before, while the others keep pulling as before, so the hub sinks onto the
bottom spokes. Nothing hangs from the top spokes; they hardly notice. (Pippard &
Francis 1931; Burgoyne & Dilmaghanian 1993; Gavin 1996, who strain-gauged real wheels
and saw the bottom spoke's tension dip once per turn.)

That is why the pre-tension matters: a spoke can only lose the tension it has. If a
landing asks the bottom spokes to lose more than they have, they go **slack**, stop
helping, and the rim must bend to carry the load. Slack spokes loosen their nipples,
fatigue and break; a rim bent past yield is a dented rim. The pre-tension is the
wheel's load budget.

Too much tension has a limit too: the rim's hoop compression can make it buckle
sideways into a saddle shape (a "taco"). The model finds that limit as well.

### 2.1 The structure model

A three-dimensional elastic frame, the kind Gavin checked his wheels against:

- the **rim** is a ring of straight beam elements (2 per spoke gap, converged to 0.02 %).
  Each has the rim's axial stiffness EA, its in-plane bending stiffness E·I_zz (about an
  axis parallel to the axle: the rim's depth), its sideways bending stiffness E·I_rr
  (about the radius: the rim's width) and its torsion G·J;
- each **spoke** is a bar from a fixed hole in the hub flange to the rim: axial stiffness
  E·A/L_eff along it, where L_eff leaves out the end that sits inside the nipple and
  does not stretch; plus, optionally, the "guitar string" stiffness T/L across it;
- the **pre-tension** enters as the spokes' T/L and the rim's hoop compression in a
  geometric (second-order) stiffness, the consistent beam-column matrices of McGuire,
  Gallagher & Ziemian (*Matrix Structural Analysis*, ch. 9). The same matrices, scaled
  up until the structure stops being positive-definite, give the buckling tension;
- a **slack** spoke is handled exactly: if a load would put a spoke into compression,
  it is removed and its pre-tension pull is taken off the rim, and the solve repeats
  until the set of slack spokes stops changing;
- the ground load reaches the rim through the tyre's beads, spread over the arc of the
  tyre's contact patch with an elliptical profile (the membrane patch of section 5).

It is solved when a wheel is derived from its spec (a few hundred unknowns, a dense
Cholesky factorisation, about 0.1 s per wheel). Per step the bike reads only numbers it
left behind.

### 2.2 The equations it is checked against

**Spoke length** (from a flange hole to the spoke seat at the effective rim diameter ERD):

    L = sqrt( (ERD/2)^2 + (D_f/2)^2 + W^2 - 2 (ERD/2)(D_f/2) cos(4 pi X / N) ) - d_hole / 2

D_f the flange's hole-circle diameter, W the flange's distance from the rim's centre
plane, X the crossings, N the spokes. For Gavin's 3X wheel this gives 299.4 / 301.3 mm;
he measured 299.4 / 301.4.

**Spoke tension from nipple torque** (ISO 16047 / VDI 2230 torque-tension relation):

    T_nipple = F ( 0.16 P + 0.58 mu_t d_2 + mu_b r_b )

P the thread pitch, d_2 its pitch diameter, r_b the mean radius of the nipple's bearing
ring, mu the friction in the thread and under the head (0.14, greased: VDI 2230's
0.10-0.16). Of 2.5 N·m, a 0.9 mm lever arm makes about 2.9-3.1 kN.

**The spokes as an elastic foundation** (Gavin eq. 5): the 36 spokes act like a
continuous spring under the rim, of stiffness per metre of rim

    k = N E A / (2 pi R) × mean over the two sides of cos^2(alpha) / L_eff

**A ring on an elastic foundation, point-loaded** (Hetényi, Gavin eq. 6-9), with
eta = sqrt(R^4 k / E I_zz + 1), alpha = sqrt((eta - 1)/2), beta = sqrt((eta + 1)/2):

    Delta = P R^3 / (4 alpha beta E I_zz) × [ (beta sinh(alpha pi) cosh(alpha pi) + alpha sin(beta pi) cos(beta pi))
                                             / (eta (sinh^2(alpha pi) + sin^2(beta pi)))  -  2 alpha beta / (pi eta^2) ]

Gavin's paper prints the two bracket terms the other way round, which comes out
negative. The order above is positive, tends to P / (pi R k) when the spokes are soft
(the rim then just floats on them), and reproduces his Figure 5 (3,640 N/mm against
the ~3,600 read off his plot).

**Hoop compression**: a ring pulled inward by a line load q carries N = q R; with q =
Σ T cos(angle) / (2 pi R), N = Σ T cos / (2 pi).

**Dish**: a wheel whose flanges sit at different distances from the rim balances
sideways only if T_L H_L / L_L = T_R H_R / L_R; the flatter side carries more tension.
The YZ's hubs are modelled symmetric for now (section 9).

---

## 3. The model checked against a real wheel (bench `spokes`)

Gavin (1996, *J. Eng. Mech.* 122(8)) strain-gauged a 36-spoke rear bicycle wheel whose
every dimension he published (Table 2: rim radius 309.5 mm, I_zz 795 mm^4, I_rr 1200 mm^4,
J 1139 mm^4, hub flange radius 22.2 mm at 36.7 / 14.1 mm, spokes 1.83 mm, 206 GPa).
Fed in unchanged (hub fixed, first-order, as he ran it):

| | this model | Gavin | |
|---|---|---|---|
| 3X spoke lengths | 299.4 / 301.3 mm | 299.4 / 301.4 mm | p.7 |
| radial stiffness, elastic foundation | 3,640 N/mm | ~3,600 (Fig. 5) | |
| radial stiffness, frame | 3,480 N/mm (0.956 of the foundation) | frame 5-7 % below the foundation (p.5) | |
| lateral stiffness | 77.3 N/mm | ~76 (Fig. 6) | |
| tangential (brake/drive) stiffness | 143 N/mm | ~158 (Fig. 7) | |
| radial 2X / 3X / 4X | 3,532 / 3,480 / 3,417 (+1.5 %, −1.8 %) | +1.7 %, −1.8 % (p.5) | |
| spoke strain, radial load at its node | 1.006 µε/N | 0.989 (Table 3) | |
| spoke strain, lateral load | 3.181 µε/N | 3.151 (Table 3 row printed "tangential") | see below |
| spoke strain, tangential load | 0.816 µε/N | 0.887 (Table 3 row printed "lateral") | see below |
| bottom spoke through a 700 kPa tyre | 1.259 N/µε | 1.439 N/µε measured (Fig. 8) | 12 % stiffer strain |

**Gavin's Table 3 has its last two rows interchanged.** Across 2X/3X/4X this model gives
lateral 3.155 / 3.181 / 3.212 µε/N against his "tangential" row 3.124 / 3.151 / 3.183 (within
1 %), and tangential 1.071 / 0.816 / 0.737 against his "lateral" 1.128 / 0.887 / 0.811 (same
trend, within 8 %). His own Figures 6 and 7 agree with the labels used here, and so does a
hand check: a right-side spoke leans 0.047 out of the wheel plane, the rim moves 13 µm per
newton sideways at 77 N/mm, so the spoke stretches 0.6 µm over 285 mm, about 2 µε before the
rim's twist adds to it; under a tangential load the spoke's tangential lean (0.064) against a
wheel that is 280 kN/m stiff in rotation gives 0.8 µε. The bench checks against the rows the
physics says they are, and says so.

The tyre test: Gavin spread the load over five points across 20° with the outer two at 0.77
of the inner three, a ratio he fitted with his elastic-foundation model, which is 5-7 %
stiffer than a frame; so a frame given the same five loads reads a little more strain (12 %).

---

## 4. The YZ250F's wheels as structures

### 4.1 Rim section

No rim maker publishes a section. The rim is modelled as a U channel (spoke bed and two
flanges) with the real outline: inner width from the rim code, 22 mm deep, flanges 11 mm
above the bead seat `[typical, confirm: measure]`, and a wall thickness chosen so the
section's mass matches the rim's mass (Pappus: mass = density × area × 2 pi × centroid
radius). Aluminium 7050-T6 class: 2,830 kg/m³, E 71.7 GPa, yield 469 MPa `[catalogue: ASM/MatWeb]`.

| | front 21 × 1.60 | rear 19 × 2.15 |
|---|---|---|
| rim mass | 1,424 g `[derived, confirm]` | 1,707 g `[catalogue: D.I.D 19 in OEM, SP6b]` |
| section outline, wall | 47.9 × 22.0 mm, 3.61 mm | 62.8 × 22.0 mm, 4.12 mm |
| area, I_zz, I_rr, J | 305 mm², 13,005, 98,026, 1,324 mm⁴ | 406 mm², 15,651, 212,434, 2,297 mm⁴ |
| neutral axis radius, ERD | 262.3 mm, 518.6 mm | 236.3 mm, 468.8 mm |

(An MX rim is 16-20 times stiffer in-plane than Gavin's bicycle rim, which is why it shares
a load over more spokes.)

### 4.2 Spokes, tension, stiffness

| | front | rear |
|---|---|---|
| lacing, hub flange, offset | 3X, Ø 90 mm, ±34 mm `[typical, confirm]` | 3X, Ø 110 mm, ±38 mm `[typical, confirm]` |
| spoke length (formula, to the ERD) | 240.2 mm | 213.6 mm |
| bracing angle (spoke to wheel plane) | 8.0° | 10.1° |
| pre-tension from 2.5 N·m | **3,116 N** (281 MPa, 26 % of the wire's strength) | **2,887 N** (209 MPa, 19 %) |
| rim hoop compression | 17.5 kN, 57 MPa (12 % of yield) | 15.9 kN, 39 MPa (8 %) |
| radial stiffness at the contact | **39.5 kN/mm** (540 × the tyre) | **53.0 kN/mm** (607 × the tyre) |
| lateral, tangential | 1.02, 7.15 kN/mm | 2.44, 17.9 kN/mm |
| frame vs Hetényi, point load | 29.0 vs 29.2 kN/mm | 41.8 vs 41.7 kN/mm |
| buckles (tacos) at | 3.0 × the pre-tension (9.4 kN a spoke) | 5.6 × (16.1 kN) |

The wheel is 540-610 times stiffer than its tyre radially (at 100 kPa): in the bike's dynamics
it is rigid, as `BikeEngineering.md` 3.2 expected. Sideways it is only 14-28 times stiffer than
the tyre, which is why a wheel can be felt flexing in a rut.

### 4.3 Spoke tension under load (tyre-spread ground load, slack allowed)

Front (static 880 N):

| case | min | max | bottom spoke | slack |
|---|---|---|---|---|
| 1 g | 2,869 N | 3,150 | 2,869 | 0 |
| 3 g | 2,549 | 3,213 | 2,549 | 0 |
| 5 g landing | 2,250 | 3,277 | 2,250 | 0 |
| 8 g | 1,731 | 3,375 | 1,731 | 0 |
| 1 g + braking at 0.9 g | 2,810 | 3,351 | 3,019 | 0 |
| 1 g + 0.6 g sideways (rut wall) | 2,128 | 3,604 | 2,128 | 0 |

Rear (static 954 N):

| case | min | max | bottom spoke | slack |
|---|---|---|---|---|
| 1 g | 2,619 N | 2,929 | 2,619 | 0 |
| 3 g | 2,269 | 3,009 | 2,269 | 0 |
| 5 g landing | 2,008 | 3,088 | 2,008 | 0 |
| 8 g | 1,551 | 3,201 | 1,551 | 0 |
| 1 g + braking at 0.9 g | 2,587 | 3,110 | 2,748 | 0 |
| 1 g + 0.6 g sideways | 2,028 | 3,221 | 2,028 | 0 |

**No spoke goes slack at a 5 g landing.** Through the tyre the first spoke slackens at
9.7 kN on the front (11.1 g of its static load) and 9.1 kN on the rear (9.6 g). But the
tyre runs out first: at 100 kPa it flattens all the way (rim strike) at 3.4 kN front (3.8 g)
and 5.2 kN rear (5.4 g), at the dirt tests' 90 / 83 kPa already at 3.4 g and 4.5 g; then the
ground pushes on the rim almost at a point, which slackens a spoke at 8.3 kN front (9.5 g)
and 8.1 kN rear (8.5 g). So the order of failure on a huge landing is: tyre bottoms, rim
dings, and only well after that do spokes go slack. That matches what riders see (pinch
flats and dented rims long before loose spokes), and it is why Yamaha's manual says 100 kPa
and 100-120 kPa on hard ground: every 10 kPa buys the rim about 0.4 g.

Note the 5 g and 8 g rows already have the tyre bottomed; past that the patch stops
growing and the table holds its spread at the rim-strike arc.

### 4.4 What the code gives the bike per step

`FSpokeInfluence::TensionN(spoke, wheel angle, radial N, tangential N, lateral N)` and
`MinTensionN(...)`: linear influence lines solved at derive time for the four positions the
lacing repeats over (every 4 holes), interpolated as the wheel turns. A microsecond. They
agree with a full solve to 1 % (bench). A negative minimum means "a spoke would be slack
now": the status line and, later, spoke fatigue can use it.

---

## 5. The tyre: "the angles of the roundness"

### 5.1 Size

A size code like 110/90-19 means: section 110 mm wide, its height 90 % of that (99 mm),
on a 19 in rim. Outside diameter = 482.6 + 2 × 99 = **680.6 mm**; the front 80/100-21 is
533.4 + 2 × 80 = **693.4 mm**. These are the numbers `SoilPhysics.md` 6b and `ADirtWheel` use,
and `Reference250.md` says to use them. Dunlop lists the MX33's successor, the MX34, at
700.0 mm and 709.9 mm (125 and 91 mm wide over the shoulder knobs): a knobby's real diameter
is the carcass size plus part of its knobs. The bench shows both; a tape measure on an MX33
decides (section 9).

### 5.2 The crown and lean

Across its width an MX tread is close to a circular arc. Through the centre and both tread
edges (half-width w, the edge dropping d below the centre) the arc's radius is

    r_c = (w^2 + d^2) / (2 d)

w = 52.5 mm, d = 35 mm gives **r_c = 56.9 mm** for the rear; 38 and 30 mm give **39.1 mm**
for the front (`SoilPhysics.md` 6b; the patents put d at 30-40 mm). That arc is the
"roundness". A round-crowned tyre is a torus: a circle of radius r_c swept around a circle
of radius R − r_c. Lean the wheel by phi and, by that geometry:

- the contact point moves **r_c sin(phi)** across the tread toward the lean;
- the contact's distance from the axle, which sets road speed for a given spin, drops by
  **r_c (1 − cos phi)**;
- the axle sits **(R − r_c) cos(phi) + r_c** above flat ground;
- the patch's lengthwise radius becomes the rolling radius above, so the carcass spring
  2 pi p sqrt(rho(phi) r_c) softens slightly.

| lean | front: moves across | front: rolling radius | rear: moves across | rear: rolling radius | rear axle height |
|---|---|---|---|---|---|
| 0° | 0 | 346.7 mm | 0 | 340.3 mm | 340.3 mm |
| 10° | 6.8 mm | −0.6 | 9.9 mm | −0.9 | 336.0 |
| 20° | 13.4 | −2.4 | 19.5 | −3.4 | 323.2 |
| 30° | 19.5 | −5.2 | 28.4 | −7.6 | 302.3 |
| 45° | 27.6 | −11.4 | 40.2 | −16.7 | 257.3 |
| 55° | 32.0 | −16.7 | 46.6 | −24.3 | 219.4 |
| 65° | 35.4 | −22.6 | 51.5 | −32.8 | 176.7 |

The rear, with the bigger crown radius, walks 1.46 times further across its tread than the
front at the same lean, and its rolling radius shrinks faster: the two ends of a leaned bike
do not roll on the same radius, one reason a bike steers itself when leaned. The tread edge
is reached at 67° (rear) and 77° (front); past it the tyre stands on its edge knob.

### 5.3 The carcass spring

The membrane model of `SoilPhysics.md` 6b, unchanged: an inflated carcass carries its load
over a patch of area about N / p. For a round tyre that patch is an ellipse 2 sqrt(2 R d)
long and 2 sqrt(2 r_c d) wide, area 2 pi d sqrt(R r_c), so

    d = N / (2 pi p sqrt(R r_c)),     k = 2 pi p sqrt(R r_c)   (+ a structural share, 0 until measured)

It is the same function as `ADirtWheel::TyreStiffnessNPerM`; on `ADirtWheel`'s own inputs the
two agree to 1 part in 10^4 (bench).

| | pressure | k | deflection at static | patch L × W | loaded r | rolling r_e |
|---|---|---|---|---|---|---|
| front | 70 kPa (mud, sand: OSM p. 10-1) | 51.2 kN/m | 17.2 mm | 218 × 73 mm | 329.5 | 341.0 |
| | 90 kPa (dirt tests, SP6b) | 65.8 | 13.4 | 193 × 65 | 333.3 | 342.2 |
| | **100 kPa (standard, OSM p. 2-5)** | **73.1** | 12.0 | 183 × 61 | 334.7 | 342.7 |
| | 120 kPa (hard ground: OSM p. 10-1) | 87.7 | 10.0 | 167 × 56 | 336.7 | 343.4 |
| rear | 70 kPa | 61.2 | 15.6 | 206 × 84 | 324.7 | 335.1 |
| | 83 kPa (dirt tests, SP6b) | 72.6 | 13.1 | 189 × 77 | 327.2 | 335.9 |
| | **100 kPa (standard)** | **87.4** | 10.9 | 172 × 70 | 329.4 | 336.7 |
| | 120 kPa (hard ground) | 104.9 | 9.1 | 157 × 64 | 331.2 | 337.3 |

Cossalter's road tyre (180 kN/m at about 2.3 bar), scaled to the same pressure, lands within
7-12 % of these. The rear under 981 N at 83 kPa deflects 13.5 mm with a 192 × 78 mm patch,
SP6b's numbers.

**Rolling radius.** The loaded radius (axle to ground) is R − d. The radius that sets speed
from spin is larger, about R − d/3 for a belted radial (Pacejka, *Tire and Vehicle Dynamics*
1.2): the tread band does not stretch, so the flattened part still "unrolls" nearly its full
length. A bias-ply MX tyre's crown stretches more and sits nearer the loaded radius; R − d/3 is
used until a roll-out test measures it.

**Damping.** Rubber and cords lose a share of each cycle's energy (the loss factor eta). As a
damper at the frequency the wheel bounces on its tyre: c = eta k / omega, a damping ratio of
eta/2. With eta = 0.10 `[typical, confirm]`, at 100 kPa: 76 N·s/m front at 15.2 Hz, 101 N·s/m rear
at 13.8 Hz.

**Rim strike.** The tyre can flatten until the rim flange meets the ground through what cannot
squash (knobs, undertread, carcass, two walls of tube): 46.0 mm front, 59.0 mm rear. Past that
`CarcassForce` adds the wheel structure's own radial stiffness. At 100 kPa that happens at
3.8 g (front) and 5.4 g (rear) of static load.

### 5.4 Where the tyre's mass is

Knobs and undertread are computed from the crown geometry (knob height × land ratio, 4 mm of
undertread, rubber at 1,150 kg/m³); the carcass, sidewalls and beads take the rest of the
published mass, spread along the carcass from bead to crown. Rear: knobs 0.98 kg, undertread
0.76, carcass 3.76 = 5.50 kg; front: 0.60 + 0.60 + 2.59 = 3.79 kg. The tube is a thin toroidal
shell filling the cavity: I = m (R_t² + 3a²/2) about the axle.

### 5.5 Mud (with `DirtMud`)

The tread goes to `DirtMud::FTread` field for field through `TreadForMud()`: RadiusM (over the
knobs), TreadWidthM, KnobHeightM, LandRatio, KnobWidthM (22 mm rear, 16 mm front
`[typical, confirm]`). The contact side (ContactWidthM, SinkageM) comes from the dirt. What
`DirtMud` hands back each step, the wheel owns as `FTyreMud`: MassKg, RadiusM (the mud
centroid's radius) and EffectiveKnobHeightM, which `EffectiveKnobHeightM()` passes back to the
dirt as the knob height to use.

**How mud feeds the wheel.** Mud is a ring of mass m at radius r. `WheelInertiaWithMud()`
adds m to the mass, m r² to the spin inertia and m r²/2 to the diametral inertia. Mud sits at
the knob roots, near the tyre's radius, so it is the most effective place to add inertia: on
the rear, 1.5 kg of mud adds 12 % to the wheel's mass but 22 % to its spin inertia (0.706 →
0.860 kg·m²); on the front, 29 %. The gyroscopic moment I_p omega Omega grows by the same share
(rear at 60 km/h and 1 rad/s: 34.6 → 42.1 N·m), so a muddy front wheel resists being steered
and leaned noticeably more, and a muddy rear takes more engine to spin up and more brake to stop.

---

## 6. The whole wheel: mass, inertia, bearings, gyroscope (bench `wheelmass`)

Part by part. Spinning parts give the spin (polar) inertia; the axle and its collars are
clamped in the fork or swingarm and do not spin.

| part | front kg | front I_p kg·m² | rear kg | rear I_p kg·m² | source |
|---|---|---|---|---|---|
| tyre | 3.787 | 0.3675 | 5.500 | 0.4852 | `[catalogue]` SP6b (MX34 front 8.35 lb; MX33 rear) |
| tube | 0.800 | 0.0715 | 1.000 | 0.0792 | `[typical, confirm]` |
| rim | 1.424 | 0.0980 | 1.707 | 0.0954 | 4.1 |
| rim lock + strip | 0.110 | 0.0074 | 0.110 | 0.0060 | `[typical, confirm]` |
| spokes + nipples | 0.976 | 0.0336 | 1.057 | 0.0299 | `[derived]` wire geometry, 6 g nipples |
| hub shell | 0.600 | 0.0006 | 1.060 | 0.0016 | front `[typical, confirm]`; rear KTM OEM 1,059 g (SP6b) |
| bearings | 0.138 | 0.0000 | 0.240 | 0.0001 | `[typical, confirm]` 6004 / 6005 |
| disc and sprocket bolts | 0.050 | 0.0001 | 0.100 | 0.0003 | `[typical, confirm]` |
| brake disc | 0.705 | 0.0074 | 0.593 | 0.0042 | `[derived]` section 7.4 |
| sprocket (48 T, aluminium) | | | 0.420 | 0.0037 | `[typical, confirm]` |
| axle (clamped) | 0.400 | | 0.500 | | `[typical, confirm]` |
| collars (clamped) | 0.080 | | 0.100 | | `[typical, confirm]` |
| **total** | **9.07** | **0.586** | **12.39** | **0.706** | |
| spin inertia as m R² | 0.54 | | 0.49 | | |
| diametral inertia (spinning parts) | 0.298 | | 0.364 | | |

The tyre, tube and rim carry 92-94 % of the spin inertia. The rear's 12.39 kg is within 6 %
of SP6b's itemised 11.7 kg (the spokes come out 1.06 kg from their geometry against 0.9, the
disc 0.59 against 0.4, and bearings, rim lock and bolts were not itemised there). The front's
9.07 kg has nothing published to check against (SP6b's 8.0 kg was not itemised); the front rim
and disc are its softest numbers.

**Gyroscope.** A spinning wheel turned at Omega (steer or roll rate) pushes back with a moment
I_p omega Omega about the third axis. Per 1 rad/s of steering or roll:

| speed | front: spin | front moment | rear: spin | rear moment |
|---|---|---|---|---|
| 20 km/h | 16.0 rad/s | 9.4 N·m | 16.3 rad/s | 11.5 N·m |
| 40 km/h | 32.0 | 18.8 | 32.7 | 23.0 |
| 60 km/h | 48.1 | 28.2 | 49.0 | 34.6 |
| 80 km/h | 64.1 | 37.6 | 65.3 | 46.1 |

**Bearings and seals.** SKF's simplified model for deep-groove ball bearings, M = 0.5 mu F d
with mu = 0.0015, gives a hundredth of a N·m at the static load; the contact seals (0.04 N·m
each) and the hub's two lip seals (0.10 N·m each) dominate: 0.37 N·m front, 0.46 N·m rear,
about 1 N at the tyre. Small next to rolling in dirt, but it is what stops a lifted wheel.

---

## 7. Brakes (benches `brakes`, `brakeheat`)

### 7.1 Where brake torque comes from

1. **The lever.** Your fingers pull 90 mm from the lever's pivot; the lever pushes the master
   cylinder's rod 20 mm from it. A lever multiplies force by the ratio of those distances:
   **4.5** (the pedal: 150 / 40 mm = 3.75) `[typical, confirm: measure]`.
2. **The master cylinder** turns that force into fluid pressure: p = F_rod / A_master. The
   front's 9.52 mm piston has 71.2 mm² of area: 450 N on the rod is 6.3 MPa (63 bar).
3. **The fluid** does not compress, so that pressure is everywhere in the line.
4. **The caliper's pistons** are much bigger: two of 25.40 mm, 1,013 mm² together
   `[manual, OSM 2027 p. 2-5]`. The same pressure on 14.2 times the area makes 14.2 times the force. In a floating caliper the
   pistons push one pad and the sliding body pulls the other pad with the same force N.
5. **Friction.** Each pad rubs the disc with mu N, at the pad's effective radius r_eff (the
   middle of the pad band for a worn-in pad: 117 mm front, 95 mm rear). Two pads:

        T = 2 mu p A_caliper r_eff,     p = F_lever × (lever ratio) / A_master

All together the front gives **64.1 N of pad clamp per newton at the lever**, and at mu = 0.45
**6.75 N·m of brake torque per newton**: a 100 N pull (two fingers, firm) is **675 N·m**. (The
2015 manual's 2 × 22.65 mm caliper, which the reference sheet carried until the 2027 OSM came in,
would give 536 N·m, 20 % less.) The OSM gives the lever's reach from the grip (100 mm standard,
86-105 mm, p. 3-24), not its ratio; 4.5 stays to be measured.

| front lever | pressure | clamp | torque | force at the tyre | front brake alone |
|---|---|---|---|---|---|
| 25 N | 15.8 bar | 1.60 kN | 169 N·m | 492 N | 0.27 g |
| 50 | 31.6 | 3.20 | 337 | 984 | 0.54 |
| 100 | 63.2 | 6.41 | **675** | 1,969 | 1.07 |
| 150 | 94.8 | 9.61 | 1,012 | 2,953 | 1.61 |
| 200 | 126.4 | 12.81 | 1,349 | 3,937 | 2.15 |

(The last column is what the brake could do; the dirt decides what happens, 7.2.)

Rear: pedal ratio 3.75, hydraulic ratio (22.65 / 9.5)² = **5.684** `[manual, OSM 2027 p. 2-5]`
(2026: (25.4 / 11.0)² = 5.332), r_eff 95 mm, **1.82 N·m per newton on the pedal**: 300 N gives
546 N·m. The 2027 change keeps the torque per pedal force within 4 % of 2026 (0.965): the higher
hydraulic ratio almost cancels the smaller disc. Yamaha's aims were mass (the disc alone is 135 g lighter here, of their 180 g)
and feel.

### 7.2 What the dirt can take, and the stoppie

A brake cannot stop a bike faster than the tyre can grip. With the soil's friction mu = tan(phi)
(phi 32° loose, 42° dense: `SoilPhysics.md` 2), the bike's centre of mass 710 mm ahead of the rear
axle and 650 mm up `[typical, confirm]`, and weight moving forward as it brakes:

    front brake alone, locks at  a = mu g a_r / (p - mu h)
    rear brake alone, locks at   a = mu g (p - a_r) / (p + mu h)
    the rear lifts (stoppie) at  a = g (p - a_r) / h

| soil | front locks at | front torque | lever force | rear locks at | rear torque | pedal force |
|---|---|---|---|---|---|---|
| loose (32°) | 0.41 g | 260 N·m | 39 N | 0.25 g | 157 N·m | 86 N |
| dense (42°) | 0.71 g | 449 N·m | **67 N** | 0.34 g | 207 N·m | 114 N |

A stoppie needs 1.18 g, 744 N·m at the front (**110 N** at the lever) and a tyre-ground friction of
1.18, more than flat dirt has. So on flat dirt the front tyre slides before the rear lifts, and
a 67 N pull already locks the front on hardpack: the brake is stronger than the ground, as
`BikeEngineering.md` 3.3 said. The interesting braking physics is in the dirt: the locked knob
ploughing, the soil failing under it, the roost thrown forward. On a rut edge or a berm, where
the tyre digs in and the ground pushes back sideways, the effective friction can exceed 1 and the
rear can lift; that comes from the dirt contact, not from here.

### 7.3 Pad friction and fade

Sintered MX pads are coded "GG"/"HH" under SAE J866 (friction 0.45-0.55 / above 0.55, measured
cold and hot, the hot test reaching about 340 °C). The model uses 0.45 at 20 °C rising to 0.47 at
300 °C, holding 0.45 at 450 °C, then falling to 0.38 at 550 °C and 0.30 at 650 °C: the fade knee is
`[typical, confirm against a maker's curve]`.

### 7.4 The disc and its heat

**Disc mass** from its dimensions: the annulus from the centre hole to the outer edge, times the
share left after the wave cut-outs and holes, times thickness, times martensitic stainless steel's
7,800 kg/m³ `[catalogue: MatWeb AISI 410]`: front 270 × 3.0 mm, **0.705 kg**; rear 220 × 4.0 mm,
**0.593 kg** (centre holes and solid share `[typical, confirm: weigh]`).

**Where the heat goes** (Newcomb & Spurr, in Limpert, *Brake Design and Safety*):
gamma = 1 / (1 + (A_pad / A_swept) sqrt(rho c k_pad / rho c k_disc)) = **0.92** to the disc, the rest
into the pads and caliper.

**Lumped disc** (one temperature; a 3 mm disc evens out in a fraction of a second):

    m c dT/dt = gamma P  -  h A (T - T_air)  -  eps sigma A (T^4 - T_air^4)  -  G (T - T_caliper)

with P the friction power |T omega|, A both faces, eps = 0.55 `[typical, confirm]`, and h from
Limpert's solid-rotor correlations (Re = rho v D / mu of air; laminar h = 0.70 (k/D) Re^0.55,
turbulent 0.04 (k/D) Re^0.8; the larger of the two, floored by natural convection from a vertical
plate, h = 1.42 (dT/L)^0.25, Holman). On a moving bike: 25 W/(m²·K) at 10 km/h, 52 at 30, 90 at
60, 124 at 90. (A disc only spinning in still air, Cobb & Saunders, gets a fifth of that: the air
the bike drives through does most of the cooling.)

**Caliper and fluid**: one lumped node (0.35 kg front, 0.25 rear, aluminium) heated by the pads'
share and by conduction from the disc (1 W/K), cooled at the same speed. Its temperature stands for
the fluid's; DOT 4 boils at **230 °C dry, 155 °C wet** (3.7 % water absorbed) `[FMVSS 116]`. This
node is the weakest part of the brake model (section 9).

### 7.5 Measured on the bench

**Ten hard stops from 60 km/h at 0.7 g, one every 30 s** (26 kJ per stop, 79 % on the front):
the front disc rises 57 K on the first stop (the lumped estimate gamma E / (m c), with no cooling,
is 58 K), then peaks 72, 107, 129, … 166 °C by the tenth; the rear 33 → 72 °C. Pad friction barely
moves (0.454-0.460); lever force 50-51 N; calipers 78 / 42 °C. Every joule is accounted for: the heat
into both brakes equals ½ m v² to 0.04 %.

**Fade (abuse): thirty stops from 60 km/h at 0.9 g, one every 8 s.**

| stop | front disc | mu | fade | lever force | caliper |
|---|---|---|---|---|---|
| 1 | 79 °C | 0.454 | 1.01 | 73 N | 21 °C |
| 6 | 311 | 0.469 | 1.04 | 70 | 65 |
| 12 | 451 | 0.449 | 1.00 | 73 | 128 |
| 18 | 510 | 0.408 | 0.91 | 81 | 187 |
| 24 | 534 | 0.391 | 0.87 | 84 | 235, dry DOT 4 boiling |
| 30 | 546 | 0.383 | 0.85 | 86 | 272 |

The same stop needs 73 N at first and 86 N at the end, and the fluid boils from about the 24th
stop: in a real brake that is the lever coming back to the bar.

**A long downhill: 2 km at 10 %, held at 30 km/h on both brakes** (182 N holding force, 1.5 kW).
By 210 s, just before the bottom of the hill (240 s), the front disc is at 174 °C and the rear at
229 °C (smaller disc, same share of the work); held on forever they would settle at 196 and 271 °C, and the run settles on the heat
balance's own solution to 0.001 %. The rear caliper would reach 192 °C, past wet DOT 4's 155 °C:
old fluid and a dragged rear brake on a long descent is a real way to lose the rear brake.

### 7.6 The front caliper bores: settled

The 2027 OSM (p. 2-5) gives the front caliper 2 × 25.40 mm, the YZ450F-size brake, as the YZ450F
2021 OSM and Yamaha's 2023 features had suggested; the 2015 manual's 2 × 22.65 mm was a placeholder
and is gone. The bench still prints what the old bores would give (536 against 675 N·m at 100 N).

---

## 8. The interface (runtime, cheap, pure where README rule 8 says so)

Derived once (`Derive*`, tens of milliseconds); per step, microseconds, no allocation.

**Tyre** (`Tyre.h`)
- `FTyreSpec`, `FrontTyreSpec()`, `RearTyreSpec()`; `DeriveTyre(Spec, RimFlangeHeightM, RimInnerWidthM)` → `FTyreDerived`
- `CarcassForce(T, PressurePa, LeanRad, DeflectionM, DeflectionRateMs, DampingNsPerM)` → `FTyreRadialForce {SpringN, DampingN, RimStrikeN, TotalN, bRimStrike}`. **Pure.** Deflection and its rate come from the multibody.
- `CarcassStiffnessNPerM(T, p, lean)`, `CarcassDampingNsPerM(T, p, omega)`
- `RollingRadiusAtLeanM`, `ContactOffsetAtLeanM`, `AxleHeightAtLeanM`, `TyreUnderLoad(T, p, lean, N)` → deflection, patch, loaded and rolling radius
- mud: `TreadForMud(T)` → `FTyreTread {RadiusM, TreadWidthM, KnobHeightM, LandRatio, KnobWidthM}` (= `DirtMud::FTread`); `EffectiveKnobHeightM(T, FTyreMud)`

**Wheel** (`WheelAssembly.h`)
- `FBikeReference`, `FrontWheelSpec(Bike)`, `RearWheelSpec(Bike)`, `DeriveWheel(Spec)` → `FWheelDerived {Tyre, Structure, Brake, Mass, StaticDeflectionM, WheelHopHz, TyreDampingNsPerM}`
- `Mass`: `TotalMassKg, RotatingMassKg, PolarInertiaKgM2, DiametralInertiaKgM2, AssemblyDiametralKgM2, Items`
- `WheelInertiaWithMud(Mass, FTyreMud {MassKg, RadiusM, EffectiveKnobHeightM})` → `FWheelInertia {MassKg, PolarKgM2, DiametralKgM2}`
- `GyroscopicMomentNm(PolarKgM2, SpinRadS, PrecessionRadS)`, `BearingDragTorqueNm(Hub, RadialLoadN)`
- Wheel spin is the multibody's degree of freedom: nothing here stores it.

**Structure** (`SpokedWheel.h`)
- `FSpokedWheelDerived {RadialStiffnessNPerM, LateralStiffnessNPerM, TangentialStiffnessNPerM, BucklingTensionScale, FirstSlackRadialLoadN, PreTension…, Influence}`
- `Influence.TensionN(spoke, WheelAngleRad, RadialN, TangentialN, LateralN)`, `Influence.MinTensionN(...)`

**Brake** (`Brake.h`)
- `FrontBrakeSpec()`, `RearBrakeSpec()`, `DeriveBrake(Spec)` → `FBrakeDerived`
- `BrakeTorque(Brake, State, LeverForceN, WheelOmegaRadS)` → `FBrakeTorque {PressurePa, ClampN, Mu, TorqueCapacityNm, TorqueNm, DissipatedPowerW, FadeRatio}`. **Pure**: call it at every RK4 stage. `TorqueNm` = −sign(omega) × capacity while the wheel slides past the pads; at omega = 0 it is 0 and the wheel solver holds the wheel as a clutch up to `TorqueCapacityNm` (as `ADirtWheel::ApplyBrake` does).
- `Step(Brake, State, DissipatedPowerW, SpeedMs, Dt)` → `FBrakeHeat {ConvectionWPerM2K, DiscTempK, CaliperTempK, bFluidBoiling}`: once per substep, with the stage-weighted average of |T omega| the RK4 stages actually dissipated (0 while the wheel is held).

**A stiffness warning for the integrator.** Past rim strike the tyre force adds the wheel's radial
stiffness (53 MN/m rear) against a 12 kg wheel: a 330 Hz oscillator. RK4 at 960 Hz is stable for
omega·dt < 2.8; this is 2.2. It is inside, but close: the rim strike should meet the ground through
the soil in series (which is far softer), not the bare structure, once the two are wired together.

---

## 9. Where this differs from `ADirtWheel`

1. **Spin inertia.** `ADirtWheel` uses 0.8 m R²: rear 1.084 kg·m², front 0.769. The part-by-part sum
   gives 0.706 (0.49 m R², 65 % of it) and 0.586 (0.54 m R², 76 %). The 0.8 put the tyre, tube and rim
   at the outside radius; the tyre's mass actually runs from the bead (241 mm) to the knobs (340 mm)
   and the rim sits at 236 mm. A wheel 35 % easier to spin up and stop changes wheelspin and locking.
2. **Rim-strike flattening.** `ADirtWheel::MaxTyreDeflectionM` uses the 19 in rim's radius for every
   preset, so its front allows 73.6 mm where the front's whole section is only 80 mm (this model:
   46.0 mm); rear 69.1 against 59.0 mm here (the model subtracts the knobs, undertread, carcass and
   tube, which cannot squash).
3. **Rear wheel mass** 12.39 kg against 11.7 (+6 %, section 6). Front 9.07 against an unsourced 8.0.
4. **Rolling radius.** `ADirtWheel` rolls on the outer radius; here the effective rolling radius
   is R − d/3, 3.6 mm less on the rear at its static load and 100 kPa (1.1 % in speed for a given spin).
5. **Pressure.** The bike runs Yamaha's standard 100 kPa `[manual, OSM 2027 p. 2-5]`; `ADirtWheel` and
   the dirt tests run 83 / 90 kPa, the soft end of Yamaha's range. At 100 kPa the carcass is 20 %
   (rear) and 11 % (front) stiffer and the static patch 9 % (rear) shorter. Both sit inside Yamaha's
   tuning range; the tyre bench prints all four pressures.
6. **Agreed exactly**: outside diameters (680.6 / 693.4 mm), crown radii (56.9 / 39.1 mm), knob
   heights (19 / 13 mm), land ratios and the carcass spring formula (to 1 part in 10^4 on
   `ADirtWheel`'s own inputs).

---

## 10. To confirm (the shopping list)

In order of how much they move the results:

1. **Lever and pedal ratios** (4.5 and 3.75): brake torque scales with them. Measure pivot-to-rod and pivot-to-finger (the OSM gives only the lever's reach, 100 mm).
2. **New disc and pad thicknesses** (3.0 / 4.0 mm, 4.4 / 6.4 mm): the 2027 OSM prints only the wear limits (2.5 / 3.5 mm, 1.0 mm); measure new parts.
3. **Spoke pre-tension**: derived from 2.5 N·m through thread and seat friction (3.1 / 2.9 kN). A spoke tensiometer reading replaces it (`FSpokeSpec::MeasuredTensionN`). Slack loads scale with it.
4. **Hub flange diameters, offsets and the cross count** (90 / 110 mm, ±34 / ±38 mm, 3X): spoke length, bracing, lateral stiffness. Measure the hubs; count crossings on the bike.
5. **Rim section and masses**: profile height 22 mm and flange 11 mm, front rim 1,424 g (derived from Warp 9's listed weights), rear 1,707 g (D.I.D). Weigh and section a rim.
6. **Tyre outside diameter**: 680.6 / 693.4 (size code) vs Dunlop's 700.0 / 709.9 mm for the MX34. Tape-measure an inflated MX33.
7. **Crown**: tread half-width and crown drop are SP6b's patent-based numbers; measure a mounted tyre's profile.
8. **Pad friction curve above 340 °C** (the fade knee) and pad size (32 × 15 cm² front, 26 × 10 rear).
9. **Disc masses** (centre hole, solid share): weigh both discs.
10. **Front share 0.48 and centre-of-mass height 0.65 m** (bike + rider): from Chassis when it exists.
11. **Tyre loss factor 0.10, structural carcass stiffness 0**: a drop test at three pressures (deflection and rebound) measures both.
12. **Tube masses** (0.8 / 1.0 kg), knob widths (16 / 22 mm), undertread 4 mm, carcass 3 mm.
13. **Bearing designations** (6004 front, 6005 rear) and seal drag (0.04 / 0.10 N·m): the fiche, and a spin-down test.
14. **Caliper thermal node** (mass, 1 W/K to the disc, area) and disc emissivity 0.55: a thermocouple on a caliper after a test lap.
15. **Effective rolling radius** R − d/3 for a bias tyre: a roll-out test.
16. Sprocket (48 T aluminium, 0.42 kg), hub masses, axle masses: weigh.

## Sources

- Gavin, H. P. (1996), "Bicycle wheel spoke patterns and spoke fatigue", *J. Eng. Mech.* 122(8), 736-742, https://people.duke.edu/~hpgavin/papers/HPGavin-Wheel-Paper.pdf (Tables 2-3, Figs. 5-8, eq. 4-9)
- Hetényi, M., *Beams on Elastic Foundation*, University of Michigan Press (1946; Gavin cites the 1956 printing, pp. 156-163); Pippard & Francis (1931, 1932), Pippard & White (1932), *Phil. Mag.*; Burgoyne & Dilmaghanian (1993), *J. Eng. Mech.* 119(3)
- McGuire, Gallagher & Ziemian, *Matrix Structural Analysis*, 2nd ed., ch. 9 (beam-column geometric stiffness)
- VDI 2230 Part 1 / ISO 16047 (torque-tension relation, friction coefficients)
- Yamaha: 2027 YZ250F Owner's Service Manual pp. 2-5, 3-24, 10-1 (rims, tyres, pressures, brake bores, wear limits, lever reach; via `Reference250.md`), 2027 YZ250F specs (Y-US, Y-EU), Yamaha Motor Japan 2027 features (rear brake), 2023 Yamaha Europe factsheet (2.15 in rear rim), YZ450F 2021 OSM (manualslib 1991360: rims, spoke torque, front 25.40 × 2, bearings), 2016 YZ250F OSM (manualslib 1162838: disc 270 × 3.0, pads, 100 kPa), CAT27 rim part numbers; all as in `Reference250.md`
- Dunlop Geomax MX34 size table, https://www.dunlopmotorcycletires.com/tires/geomax-mx34 ; Buchanan's spoke kits, https://www.buchananspokes.com/products/spoke_kits_yamaha.asp ; Warp 9 rim listings
- `docs/SoilPhysics.md` 6 and 6b (tyre sizes, crown, membrane spring, masses; patents US 7,874,330 and EP 3,047,981)
- Cossalter, *Motorcycle Dynamics* (road tyre radial stiffness); Pacejka, *Tire and Vehicle Dynamics*, 3rd ed., 1.2 (effective rolling radius)
- SKF General Catalogue, "Friction" (mu = 0.0015, deep-groove ball bearings)
- Limpert, *Brake Design and Safety* (heat partition, solid-rotor convection); Holman, *Heat Transfer* (vertical-plate natural convection); Cobb & Saunders (1956), rotating disc in still air; Incropera & DeWitt, Table A.4 (air at 300 K)
- SAE J866 friction codes (via Wikipedia "Brake pad"); FMVSS 116 brake fluid boiling points (via Wikipedia "Brake fluid"); MatWeb AISI 410 and 7050-T7451
