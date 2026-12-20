# Chassis: frame, steering head, swingarm and linkage, sag, anti-squat, masses

*Phase 2, 2026-12-20. Code: `Source/BikeLab/Bike/Chassis/`, namespace
`DaBike::Chassis`. Benches: `python Tools/BikeBench/bench.py --only Chassis
geometry linkage sag antisquat mass` (41 checks, 0 failed). The machine:
the 2027 Yamaha YZ250F (`docs/bike/Reference250.md`). Library rules:
`docs/bike/README.md`.*

The chassis is the skeleton everything else hangs on: where the steering
head sits and how it leans, where the swingarm pivots, how the rear linkage
turns wheel movement into shock movement, how far the bike sinks under its
own weight and the rider's, and where all the mass is. None of it is tuned.
Every number is a published dimension, a measurement off a scaled photo of
the real bike, or derived from those, and each bench compares what the model
does with what the real bike is published to do.

| file | what it holds |
|---|---|
| `ChassisFrame.h` | the frame convention and the small vector types |
| `RearLinkage.h/.cpp` | swingarm, relay arm, connecting rod, shock mounts; exact position and velocity solution; bench `linkage` |
| `ChassisGeometry.h/.cpp` | steering head, fork, sprockets, frame shape; `BuildChassis`, `PlaceOnGround`, `SteerPoint`; bench `geometry` |
| `TouchPoints.h` | pegs, grips, bars, seat line, knee width (for the rider) |
| `ChassisMass.h/.cpp` | parts list, bodies, CoG, inertias, the posed rider; bench `mass` |
| `ChassisSag.h/.cpp` | static and race sag as an equilibrium; bench `sag` |
| `AntiSquat.h/.cpp` | chain line, anti-squat two ways, fork anti-dive; bench `antisquat` |
| `ChassisBenchRef.h` | the stand-in coil springs and published sag numbers the benches use |

---

## 1. The frame everyone shares

- **3D, right-handed: x forward, y left, z up, metres.** The side view is the
  x-z plane at y = 0, the bike's centre plane.
- **Origin: the swingarm pivot axis**, on the centre plane.
- **Axes level with flat ground when the bike stands on both wheels with both
  suspensions fully extended** (unladen, topped out). In that pose the ground
  is the plane z = -0.5205 m (the pivot is 520.5 mm up) and both tyres touch it.
- Rotations about +y follow the right-hand rule: positive turns +x toward -z.
  So a **positive swingarm rotation lifts the rear axle**, and a **positive
  frame pitch is nose down**.
- Fork travel is measured along the fork; rear wheel travel is the rear
  axle's rise along the frame's z axis (how manufacturers quote it). Both are
  0 topped out and positive compressing.

Everything frame-fixed (steering head, linkage and shock mounts,
countershaft, rider touch points) is given in this frame.
`PlaceOnGround(chassis, forkTravel, rearTravel)` stands the bike on flat
ground at any travel and returns the frame's pitch and height, both contact
patches (in frame and ground coordinates), wheelbase, rake and trail.
`FrameToGround` / `GroundToFrame` convert points. Ground coordinates have
their origin on the ground straight below the pivot, x forward along the
ground, z up.

**Pure functions.** Every geometry and linkage function computes from the
travel or angle it is handed and remembers nothing (README rule 8): the
linkage's circle-intersection branch is fixed once when the linkage is
built, never taken from the last call, so RK4's trial states get the same
answer every time.

---

## 2. Where the numbers come from

**The 2027 Owner's Service Manual** (via Reference250.md) gives the
whole-bike numbers: wheelbase 1480 mm, caster (rake) 27.0°, trail 120 mm,
seat height 970 mm, ground clearance 350 mm, curb mass 107 kg, fork travel
310 mm, rear wheel travel 295 mm, shock eye-to-eye 460.5 mm, shock spring
54 N/mm with 7.0 mm preload, race sag 90-100 mm, sprockets 13/49, 520 chain.
It does **not** print the swingarm length, the pivot positions, the leverage
curve, the triple-clamp offset, the weight distribution or the CoG.

**Those were measured on a photo of the real bike.** Cycle News's 2027 launch
gallery has a clean side photo of the bike on a stand ("yz.jpg", 1000 × 667
px, right side) and a close-up of the left side ("yz4.jpg"). The method:

1. Find the two wheel centres from the tyre silhouettes (top, bottom, left,
   right edges). The silhouettes are round to the pixel (284.5 × 284.5 px
   front, 278.5 × 278.5 rear), so the camera looked square at the bike.
2. Level the picture: rotate it (1.63°) until a single straight line touches
   the bottom of both tyres. That is exactly the frame definition in §1 (the
   bike is on a stand, so both suspensions are topped out).
3. Scale it by the published 1480 mm wheelbase: 2.474 mm per pixel. (The
   tyre diameters then come out 704 and 689 mm: the knobs on top of the
   nominal 693 / 680.)
4. Read off each point relative to the swingarm pivot bolt, zooming to 4-10×.
   Each point is good to about ±1.5 px, i.e. **±4 mm**.

The left-side close-up gave the countershaft position, scaled by counting 20
links of the 520 chain (15.875 mm pitch).

**How we know the photo is right.** Things the photo was not fitted to,
checked against published numbers:

| check | photo / model | published |
|---|---|---|
| connecting rod, eye to eye | 142.4 mm | 142.0 mm [catalogue] |
| front axle, derived from rake/trail/wheelbase vs photo | 4.6 mm apart | (independent) |
| fork tube angle vs derived steering axis | 1.2° apart | ±1° line fit |
| seat height at static sag | 976 mm | 970 mm [manual] |
| ground clearance at static sag | 351 mm | 350 mm [manual] |
| top of the bars at static sag | 1275 mm | overall height 1275 mm [manual] |
| fork length (axle to top clamp) | 954 mm | KTM 250 SX-F: 950 mm [manual, KTM] |
| swingarm length | 585.3 mm | Honda CRF250R: 585.2 mm |

---

## 3. Steering head: rake, offset, trail

**What trail is.** Draw the steering axis down to the ground. It hits the
ground *ahead* of where the front tyre touches it. That distance is the
trail (120 mm here). Because the tyre's contact patch trails behind the axis
like a shopping-trolley caster, any sideways force at the patch swings the
wheel back into line: trail is what makes the front wheel self-centre and
what makes a bike steer itself into a lean. More trail: more stable, heavier
steering. Less trail: quicker, nervier.

**The equations.** With rake ε (axis angle from vertical), total offset d
(axis to axle, square to the axis) and front rolling radius R:

    mechanical trail  a   = (R sin ε - d) / cos ε
    normal trail      a_n = a cos ε = R sin ε - d

**Deriving the front end.** Yamaha publishes rake, trail and wheelbase, read
with the bike standing on its own wheels (static sag; JIS practice
[typical, confirm]). So `BuildChassis` solves for the three unknowns that
fix the front end in the frame (the steering axis's angle, the total offset,
and the front axle's position) such that, stood on the ground at static sag,
the bike shows exactly 27.0° / 120 mm / 1480 mm. Each published number is
nearly a function of one unknown, so a direct correction loop converges to
machine precision. The static sag it is read at (fork 32.4 mm, rear 35.6 mm)
comes from the sag bench (§5), and the sag bench checks the two agree to 1 mm.

| result | value | tag |
|---|---|---|
| steering axis angle to the frame's z axis | 26.74° | [derived] (the bike pitches 0.26° nose up at static sag, giving 27.00°) |
| total offset | 50.4 mm | [derived] |
| triple-clamp offset | 25.0 mm | [typical, confirm] (YZ-F clamps sold as 25 mm) |
| **axle-bracket offset** | **25.4 mm** | [derived]: total minus clamps |
| front axle, topped out | (927.5, -174.0) mm | [derived]; photo (923.0, -173.1) |
| top / bottom clamp centres on the axis | (453.2, 655.4) / (556.8, 449.8) mm | heights [measured, photo] |
| fork length topped out (axle to top clamp) | 954 mm | [derived] |

The axle-bracket offset is a real finding: a 25 mm clamp alone would give
141 mm of trail, not 120. The axle bracket at the bottom of the upside-down
fork must hold the axle about 25 mm ahead of the fork tube. Honda's 250
(27.55°, 117 mm, 22 mm clamps, same tyre) implies 35 mm, so this is how MX
forks are built, and the photo agrees within its resolution.

**Geometry against travel** (bench `geometry`; pitch + is nose up):

```
pose                        fork  rear   pitch   rake   trail  n.trail  wheelb.  pivot h  seat h
topped out                     0     0   -0.00   26.74   118.2   105.5   1484.3   520.5  1009.9
static sag (bike alone)       32    36   +0.26   27.00   120.0   106.9   1480.0   487.5   976.3
race sag (80 kg rider)        61    89   +1.34   28.08   127.7   112.7   1478.4   445.0   931.3
hard braking, rear light     200    40   -5.63   21.11    79.8    74.4   1413.2   424.1   923.6
fork bottomed, rear topped   310     0  -11.63   15.11    41.4    40.0   1374.3   404.6   909.6
accelerating, fork light      30   150   +4.70   31.44   152.8   130.4   1503.0   418.3   895.6
landing, both bottomed       310   295   +0.76   27.51   123.6   109.6   1362.0   233.2   720.8
```

```
rake (deg)     rear 0      50     100    150    200    250    295
fork   0      26.74  28.65  30.54  32.41  34.28  36.15  37.86
      50      24.99  26.95  28.88  30.79  32.70  34.61  36.35
     100      23.19  25.19  27.16  29.11  31.06  33.01  34.78
     150      21.34  23.38  25.39  27.38  29.36  31.35  33.15
     200      19.44  21.52  23.57  25.59  27.60  29.62  31.46
     250      17.50  19.62  21.69  23.75  25.79  27.84  29.70
     300      15.52  17.66  19.77  21.85  23.92  25.99  27.88

trail (mm)     rear 0      50     100    150    200    250    295
fork   0      118.2  131.9  145.9  160.3  175.2  190.8  205.6
      50      105.9  119.6  133.6  147.8  162.5  177.9  192.5
     100       93.6  107.3  121.1  135.3  149.8  165.0  179.3
     150       81.3   94.9  108.7  122.7  137.1  152.1  166.1
     200       68.9   82.5   96.2  110.1  124.3  139.1  152.9
     250       56.4   70.0   83.6   97.4  111.5  126.0  139.6
     300       43.9   57.5   71.0   84.6   98.6  112.9  126.3
```

**Under braking** the fork dives and the rear rises: at 200 mm of fork and
40 mm of rear the rake has steepened from 27° to 21° and the trail halved to
80 mm. That is why a bike turns in sharply on the brakes and why it can feel
nervous braking into a rough corner. With the fork bottomed and the rear
topped out, the trail is down to 41 mm. Accelerating (rear squatting, fork
light) does the opposite: 31° and 153 mm, the stable, wide-running feel out
of a corner.

**Steering-axis effects** (upright bike, Cossalter ch. 1): the wheel's steer
angle on the ground is atan(tan δ cos ε): 20° at the bars is 18.0° on the
ground; full lock 43° [typical, confirm] is 39.7°. Gravity's "flop" lever
trail × sin ε × cos ε = 48.5 mm: once the bars are turned, the front of the
bike drops a little, and the front load pulls the bars further, which is why
a parked bike's bars flop to lock.

---

## 4. The rear linkage (the core)

**What it is.** The rear shock does not bolt to the swingarm. On the Yamaha
(the manual's torque table names the joints: "relay arm bolt (swingarm
side)", "connecting arm bolt (relay arm side)", "connecting arm bolt (frame
side)"):

- the **swingarm** pivots on the frame and carries the axle and, on a lug
  under its front, the **relay arm** (tuners say rocker or knuckle): a
  triangle with three bearings;
- the **connecting rod** (the "dog bone", 142.0 mm) joins the relay arm to a
  frame mount below the pivot;
- the **shock** runs from a frame mount under the seat down to the relay arm.

**Why the spring feels stiffer deep in the stroke.** As the wheel rises the
swingarm lifts the relay arm, but the rod holds the relay arm's lower corner
back toward the frame, so the relay arm turns, and turns faster and faster
as the rod and relay arm line up. The shock end of the relay arm is driven up
more and more per millimetre of wheel movement. At the top of the travel the
wheel moves 2.74 mm for every 1 mm of shock; at the bottom only 1.36 mm. That
number is the **leverage ratio** LR = d(wheel travel)/d(shock stroke). The
spring's force reaches the wheel divided by LR, and its stiffness divided by
LR², so the same 54 N/mm spring feels like 7.2 N/mm at the wheel at the top
and 29.3 N/mm at the bottom: soft over small bumps, hard to bottom on a big
landing. This is the "rising rate".

**The solution, exact.** Points at full extension: swingarm pivot P = 0,
relay pivot R and axle on the swingarm, rod pin A and shock eye S on the
relay arm, rod frame mount F and shock top T on the frame.

    Position, for a swingarm rotation psi (about +y):
      R(psi)    = Rot(psi) R0,      axle(psi) = Rot(psi) axle0
      A         = the intersection of the circle |A - R| = |RA| and the
                  circle |A - F| = 142.0 mm (the branch is fixed at build)
      S         = R + |RS| (cos(phi_A + beta), sin(phi_A + beta)),
                  phi_A = angle of A - R, beta = the relay arm's fixed angle ASR
      shock length = |S - T|,  stroke = 460.5 mm - |S - T|
      wheel travel = axle_z(psi) - axle_z(0)

    Velocity (per unit swingarm rate; w x r = (w r_z, -w r_x) in x-z):
      v_R + w_relay x (A - R) = w_rod x (A - F)      two equations, two unknowns
      v_S = v_R + w_relay x (S - R)
      dW/dpsi = -axle_x,   ds/dpsi = -(S - T)/|S - T| . v_S
      LR = (dW/dpsi) / (ds/dpsi),   wheel rate = k_shock / LR^2

No fitted curve anywhere: the ratio is the derivative of the exact
mechanism, checked against a finite difference of the position solution to
1e-6.

**How the pivots were found.** The relay arm, rod and their frame mount sit
below the swingarm and are visible in the side photo. The rod is the
H-section bar, one end on a frame boss below and behind the pivot (F), the
other on the relay arm (A); it measures 142.4 mm against the catalogue's
142.0 mm, so the identification and the scale both hold (A is slid 0.4 mm
along the rod to close the loop at exactly 142.0). Of the relay arm's two
other bolts, the one on the boss just under the swingarm is R and the lowest
one is the shock eye S: of all six ways to assign the visible bolts, this is
the only one that gives a rising rate at all, and it matches Yamaha's layout.
The shock top mount T is hidden behind the side panel in every photo, so it
is **solved**: it is the one point that is 460.5 mm [manual] from S topped
out and 460.5 - 137 mm from S at 295 mm of wheel travel [manual], the
intersection of two circles.

| point (topped out) | x, z mm | source | confidence |
|---|---|---|---|
| rear axle | (-556.8, -180.5) | photo | ±5 mm; swingarm 585.3 mm |
| relay pivot R | (-164.9, -103.2) | photo | ±4 mm, and the curve is sensitive to it (table below) |
| rod pin A | (-168.2, -145.2) | photo, closed to 142.0 | ±4 mm |
| shock eye S | (-111.3, -158.6) | photo | ±4 mm, curve insensitive |
| rod frame mount F | (-36.5, -92.1) | photo | ±4 mm, sensitive |
| shock top T | (-45.8, 297.2) | solved (460.5 / 137 / 295) | as good as the 137 mm stroke placeholder |
| countershaft | (71, -5) | photo yz4.jpg | ±8 mm |

Relay arm sides R-A 42.2, R-S 77.1, A-S 58.4 mm; the shock leans 8° forward
at the top.

**The curve** (bench `linkage`, 54 N/mm spring):

```
  wheel   shock   shock    LR      wheel rate   transm.  relay arm
  travel  stroke  length  dW/ds   (54 N/mm)    angle    turned
  mm      mm      mm      -       N/mm         deg      deg
     0.0     0.0   460.5  2.737     7.21         63.6      0.0
    25.0     9.2   451.3  2.676     7.54         69.0      2.3
    50.0    18.7   441.8  2.610     7.93         74.6      4.7
    75.0    28.4   432.1  2.537     8.39         80.1      7.0
   100.0    38.4   422.1  2.459     8.93         85.9      9.5
   125.0    48.8   411.7  2.374     9.58         91.7     12.1
   150.0    59.5   401.0  2.281    10.37         97.8     14.9
   175.0    70.7   389.8  2.179    11.37        104.2     17.8
   200.0    82.5   378.0  2.064    12.68        110.9     21.1
   225.0    95.0   365.5  1.931    14.48        118.3     24.8
   250.0   108.5   352.0  1.774    17.17        126.4     29.0
   275.0   123.4   337.1  1.574    21.79        135.7     34.2
   295.0   137.0   323.5  1.358    29.29        144.8     39.5
```

Against the published shapes (no YZ250F curve is published):

| quantity | model | published |
|---|---|---|
| wheel travel at full stroke | 295.0 mm | 295 mm [manual, OSM 2027 p. 2-6] (by construction) |
| average LR | 2.153 | 295 / 137 [derived] |
| Race Tech "% rise in rate", (LR@50 - LR@250)/LR@50 | 32.0 % | '04 KX250F 15 %, '04 YZ250 33 % [measured, Race Tech ShockClock Help 8] |
| wheel-rate increase 50 → 250 mm | ×2.16 | "approximately a factor of two" (Restackor) |
| first / last 50 mm band ratio | 2.67 / 1.60 | 2009 KX450F, forum ShockClock: 2.86 / 1.72 |

**Sensitivity.** Moving each photo point by its own uncertainty (3.7 mm) and
re-solving T:

```
  moved              LR top  LR bottom  rise %  transm. bottom  T (x, z) mm
  nominal            2.737   1.358      32.0     144.8        ( -45.8,  297.2)
  R aft              3.003   1.052      39.3     158.7        (  40.6,  276.1)
  R fwd              locks before full travel
  R up               locks before full travel
  R down             2.866   1.123      36.3     158.0        (  40.3,  276.2)
  S aft / fwd        2.707 / 2.750   1.364 / 1.359   31.0 / 32.4
  F fwd              2.944   1.093      38.2     156.8        (  11.4,  285.3)
  F up               2.833   1.254      35.2     150.2        (  14.4,  284.4)
  F aft / F down     locks before full travel
```

So: the top half of the curve is solid (±0.15 in LR), the shock eye S hardly
matters, but **R and F decide the bottom of the stroke** and the photo
cannot pin them closer than a few millimetres. Read the bottom 50 mm of the
curve as indicative.

**A flag.** At full travel the rod and relay arm meet at 144.8°. Norton's
design guideline for linkages is to stay between 40° and 140°; at 180° the
mechanism locks (toggle), here at 329 mm of wheel travel, 34 mm past full
travel. Running close to toggle at the very bottom is what makes the end of
the stroke so stiff (LR 1.36), and it may be deliberate (bottoming
resistance), or the photo's R or F may be a few millimetres off.

**What 312 mm (Yamaha USA's figure) would have needed.** Same relay arm, rod
and shock: the shock top mount 96 mm further forward and 25 mm lower, the
shock leaning 20° (LR 3.08 → 1.23, 155° at the bottom); or, keeping this
mount, a 151 mm shock stroke. The manual settles it at 295 mm. 312 mm was the
2025-26 figure (same relay arm and rod, earlier frame and shock).

---

## 5. Sag: the check that the spring, the linkage and the masses agree

**What sag tells a mechanic.** Put the bike on a stand (wheels hanging,
suspension topped out), measure from the axle to a mark on the rear fender.
Take it off the stand: the bike sinks under its own weight (**static** or
"free" sag). Put the rider on in gear: it sinks more (**race** sag, Yamaha's
"sunken length"). Race sag sets the bike's ride height and attitude, so it is
set first, with the spring preload ring. Then the static sag says whether the
spring suits the rider: too little static sag means the spring is too soft
for that rider (lots of preload was needed to hold them up), too much means
it is too stiff. Because both depend on the masses, the CoG and the whole
leverage curve, getting both right from first principles is the strongest
test the chassis has.

**The equilibrium.** On flat ground, with the bike's parts and the rider
placed at the current pose:

1. Weight split: W_front = W x_CoG / wheelbase (moment balance about the rear
   contact patch); W_rear = W - W_front.
2. Front (virtual work along the fork): F_fork(s_f) = (W_front - m_unsprung,f g) cos(rake).
3. Rear (virtual work in wheel travel): F_shock(s) / LR = W_rear (d axle/dW · up)
   - g Σ m_i (d r_i/dW · up) over the swingarm, wheel, relay arm and rod.
4. The pose changes the split (pitch, CoG position), so the front and rear
   solves alternate until both move less than 1e-10 m (4-5 passes).

The fork and shock are the Suspension area's; their forces come in as
functions of their own travel. The bench feeds a plain coil at the manual's
numbers: shock 54 N/mm, preload 7.0 mm (378 N) [manual, OSM 2027 p. 2-6,
10-4]; fork 2 × 4.7 N/mm [manual, OSM 2027 p. 10-3] with 5 mm preload
[typical, confirm]. Rider 80 kg in gear, seated, Winter segment model (§6).

**At the manual's settings** (bench `sag`):

```
static sag (bike alone, full tank) rear 35.6 mm (shock 13.2, LR 2.649)  fork 32.5 mm   loads F 508 / R 541 N (48.4 % front)
race sag (80 kg rider)             rear 88.7 mm (shock 33.9, LR 2.495)  fork 61.2 mm   loads F 818 / R 1016 N (44.6 % front)
```

| quantity | model | published |
|---|---|---|
| static sag at 7.0 mm preload | 35.6 mm | tuners' 25-40 mm; KTM 250 SX-F manual 35 mm |
| race sag, 80 kg rider, 7.0 mm preload | **88.7 mm** | **90-100 mm** [manual, OSM 2027 p. 10-3] |
| riders the window fits at 7.0 mm preload | 82-99 kg in gear | |
| preload for 100 / 90 mm, 80 kg rider | 2.0 / 6.4 mm | adjuster 1.5-18.0 mm [manual, OSM 2027 p. 3-32] |
| sag per turn of the preload ring (1.5 mm) | 3.4 mm | |

**Reading it.** The model, built only from photo pivots, the manual's spring
and preload, and a parts list closed against 107 kg, puts an 80 kg rider
1.3 mm under Yamaha's window, and puts the window on riders of 82-99 kg in
gear (a 75-92 kg rider plus kit). The static sag sits mid-band. The
procedure works: the window is reachable inside the adjuster for this rider.
Nothing was bent to get there. The one unpublished number that moves this
most is the **shock stroke** (137 mm is an Öhlins replacement's, metal to
metal):

```
stroke 130.0 mm: top mount (  16.7, 283.8), LR top 2.931 / sag 2.605 / bottom 1.437, race sag 99.0 mm, static 41.2 mm
stroke 132.0 mm: top mount (   1.8, 287.8), LR top 2.877 / sag 2.574 / bottom 1.412, race sag 96.1 mm, static 39.6 mm
stroke 135.0 mm: top mount ( -24.2, 293.6), LR top 2.795 / sag 2.528 / bottom 1.378, race sag 91.7 mm, static 37.2 mm
stroke 137.0 mm: top mount ( -45.8, 297.2), LR top 2.737 / sag 2.495 / bottom 1.358, race sag 88.7 mm, static 35.6 mm
stroke 140.0 mm: top mount ( -98.1, 301.7), LR top 2.632 / sag 2.438 / bottom 1.335, race sag 83.5 mm, static 32.8 mm
```

A 132 mm stroke (what the 2015 YZ250F's KYB shock had [manual, OSM15])
centres an 80 kg rider in Yamaha's window. That, and the testers' 2027
baselines (KF 103 mm, CN-R 105 mm, which on a 137 mm stroke would need 0.6 mm
of preload, under the adjuster's 1.5 mm minimum), both point to a usable
KYB stroke nearer 132 than 137. The spec keeps the shared sheet's 137 mm
until the stroke is measured; switching is one field
(`FRearLinkageSpec::ShockStrokeM`) and the geometry pose then needs the new
static sag (the sag bench says so if it drifts).

**Cross-check against the 2025-26 bike** (same relay arm and rod, 312 mm
travel, Öhlins 460/137 shock; printed only, because its frame was different):
at JBI's 8 mm preload an 80 kg rider gets 104.7 mm, inside JBI's 101-106 mm,
and the spring rate needed for 104 mm sag for JBI's stock-spring rider band
(155-170 lb + gear) is 54.6 N/mm against JBI's 54. The same linkage and mass
model reproduces a tuner's spring chart for the earlier bike, which is good
independent evidence that the relay arm and rod geometry is right.

---

## 6. Masses, centres of gravity, the rider

**The bike, part by part** (bench `mass`). Few part masses are published, so
most are physically argued estimates [typical, confirm]; positions are read
off the photo where the part is visible. The list is closed against the
manual's 107 kg by one "remainder" line (fasteners, hoses, cables, guards),
which must stay under 5 kg; it is 2.0 kg.

```
  part                                           body               kg       x       z   (frame mm, topped out)
  engine with 1.2 L oil                          frame (sprung)     27.00    170     100
  main frame, aluminium beam                     frame (sprung)     10.00    280     280
  rear subframe                                  frame (sprung)      1.50   -300     380
  fuel tank, empty / fuel 6.2 L                  frame (sprung)   1.20/4.60   20  380/360
  airbox, filter, throttle body                  frame (sprung)      1.80    330     400
  radiators, coolant, hoses                      frame (sprung)      3.20    450     300
  exhaust header / silencer                      frame (sprung)   1.50/2.00  200/-480  170/280
  seat / bodywork                                frame (sprung)   1.20/2.20  -150  460/420
  battery / wiring, ECU                          frame (sprung)   0.70/1.00  -150/100  300
  footpegs / brake pedal / shift lever           frame (sprung)   1.00/0.80/0.30
  drive chain 520                                frame (sprung)      1.70   -243     -93
  shock with spring and reservoir                frame (sprung)      4.20    -72     115
  triple clamps, stem, bearings                  steering (sprung)   2.20    516     558
  handlebar, controls, master cylinders          steering (sprung)   2.20    420     730
  fork uppers (outer tubes, cartridges, springs) steering (sprung)   5.80    583     452
  number plate, front fender                     steering (sprung)   0.60    670     500
  fork lowers / front caliper                    fork lowers      3.20/0.60  837  -51/-94
  front wheel (tyre 3.8 kg from SP6b)            front wheel         7.70    927    -174
  swingarm / rear caliper / chain guide          swingarm      4.60/0.50/0.25
  rear wheel (tyre 5.5 kg from SP6b)             rear wheel         10.40   -557    -180
  relay arm / connecting rod (466 g, catalogue)  linkage          0.55/0.47
  remainder                                      frame (sprung)      2.03    111     195
```

| result (static sag) | value | published / literature |
|---|---|---|
| sprung / unsprung front / unsprung rear | 78.7 / 11.5 / 16.8 kg | |
| weight on the front wheel | 48.4 % | Honda CRF250R 48.6 % (full tank) |
| CoG height, bike alone | 636 mm | ~0.6 m [typical, confirm] |
| pitch inertia, bike frozen rigid (wheel spin excluded) | 24.6 kg m², radius of gyration 479 mm | |
| bike + 80 kg rider seated, race sag | 187 kg, CoG 841 mm high, 44.6 % front, 48.7 kg m² | |
| bike + rider standing, race sag | CoG 925 mm high, 47.1 % front, 61.7 kg m² | |

Per body (for the multibody), at static sag: frame 67.9 kg at (111, 195) mm,
Iyy 5.98 kg m²; steering 10.8 kg at (541, 533), 0.33; fork lowers 3.8 kg;
front wheel 7.7 kg; swingarm 5.35 kg at (-261, -71), 0.18; rear wheel 10.4
kg; relay arm 0.55; rod 0.47. `ComputeBikeMass` gives these at any pose.

**The rider** is Winter's segment model (Biomechanics and Motor Control of
Human Movement, 2009, Table 4.1 after Dempster): mass fractions (trunk 49.7 %,
head and neck 8.1 %, thigh 10 %, shank 4.65 %, foot 1.45 %, upper arm 2.8 %,
forearm 1.6 %, hand 0.6 %), lengths as fractions of height, centre-of-mass
positions and radii of gyration per segment. 80 kg in gear [typical, confirm]
(JBI rates the stock spring for 70-77 kg in everyday clothes, plus 6-8 kg of
kit), 1.78 m tall [typical, confirm]. Posed on the touch points by solving each
leg and arm as a two-link chain: ball of the foot on the peg, hands on the
grips (the grips are wider than the shoulders, so part of the reach is
sideways), trunk leaning until the elbows are bent to 75 % of full reach.

```
seated  : hip (-50, 580) knee (241, 255) ankle (-134, 28) shoulder (-13, 1091)  trunk lean 4 deg, knee 79 deg
          CoG (18, 710) mm, 1198 mm above the ground at static sag; Iyy 9.8 kg m^2
standing: hip (-30, 855) knee (49, 426) shoulder (263, 1276)                   trunk lean 35 deg, knee 145 deg
          CoG (110, 906) mm, 1394 mm above the ground; Iyy 11.8 kg m^2
```

Standing raises the rider's CoG 196 mm and moves it 92 mm forward. The
posture numbers are placeholders for the Rider area, which owns the real
rider; the chassis only needs a CoG for sag and anti-squat.

---

## 7. Anti-squat, and why the fork has no anti-dive

**Anti-squat** (bench `antisquat`). Open the throttle: the ground pushes the
rear tyre forward, and the pitching moment moves weight onto the rear (traction
× CoG height / wheelbase), which tries to squash the shock. But the traction
force acts at the contact patch, well below the pivot, and pulls the swingarm
down and forward, which extends the shock; the chain's top run pulls too.
Anti-squat is the ratio: 100 % means they cancel, the rear holds its height
under power; more than 100 % the rear rises and the tyre is pressed harder;
less, it squats.

    per unit traction F = 1, about the pivot (ground axes):
      chain tension     T = F R_tyre / r_sprocket          (wheel torque balance)
      extending moment  = -[M(F at the contact patch) + M(T along the chain line)]
      squashing moment  = (F h / p) x (horizontal distance pivot -> contact patch)
      anti-squat        = extending / squashing

Foale's construction gives the same thing graphically: the chain line meets
the swingarm line at an instant centre; the line from the rear contact patch
through it, at angle σ, gives AS = tan σ / (h / p). The bench checks the two
agree to 4e-14 % wherever the chain runs free.

**The chain slider.** The photo shows the top run riding over the swingarm's
chain slider just behind the pivot (34 mm above the pivot centre, while a
free sprocket-to-sprocket line would pass 19 mm above it). When it does, the
pull on the swingarm acts along the span from the countershaft to the slider,
not the free tangent. Because the slider is roughly a circle about the pivot,
that pull line is tangent to it: its lever about the pivot is the slider's
radius, whatever the countershaft sprocket. In this model the chain rides the
slider for the first 125-140 mm of travel (later with a smaller countershaft
sprocket), which covers sag. Foale's construction
does not hold there (it assumes the line is tangent to the rear sprocket);
the moment method does.

```
  travel  CoG h   13/49 stock  12/49        14/49        13/48        13/50
      0    883     119.1        119.1        119.1        118.5        119.6
     50    859     112.5        112.5        112.5        111.9        113.1
    100    835     105.9        105.9        105.9        105.4        106.5
    125    823     102.6        102.6        102.0        102.0        103.2
    150    811      98.2         99.3         96.2         97.8         98.5
    200    786      86.4         88.4         84.4         85.9         86.9
    250    761      74.0         76.1         72.0         73.4         74.6
    275    748      67.6         69.7         65.5         66.9         68.2
```

At race sag (89 mm) the stock gearing gives **107 %** (datamc: "at static sag
anti-squat is close to 100 percent"), falling through the travel as the
literature says it should. Gearing: a bigger rear sprocket adds about 0.6
points per tooth everywhere (less chain tension for the same drive); a smaller
countershaft sprocket adds about 2 points per tooth, but only once the chain
leaves the slider. On the slider the countershaft size does nothing.

**Anti-dive.** A telescopic fork has no linkage to react braking, so it has
no anti-dive. Worse, its slider is raked: the braking force at the contact
patch has a component F sin(rake) *along* the fork that pushes it in, on top
of the weight transfer's F (h/p) cos(rake). As a fraction of the
weight-transfer part that is -tan(rake) p / h: **-73 %** at a braking pose
(23° rake, 1432 mm wheelbase, 831 mm CoG with rider). The front brake makes
the fork dive 73 % more than weight transfer alone would. (The caliper is
bolted to the fork lower, so its torque stays inside the unsprung assembly
and adds nothing.)

---

## 8. The front assembly about the steering axis

Clamps, bars, fork uppers (steering, sprung), fork lowers and the front wheel
turn together: 22.3 kg, **0.511 kg m² about the steering axis** (the clamps,
bars and uppers alone 0.213), CoG 33 mm ahead of the axis. Built from the
parts' masses and positions plus each part's own box inertia projected on the
axis; the wheel contributes its diametral inertia (half its 0.50 kg m² spin
inertia, thin ring) [typical, confirm]. This is what the rider's hands
accelerate when steering, and with trail and the wheel's spin it sets how fast
the front wobbles.

---

## 9. Rider touch points (`TouchPoints.h`)

Left side given (right is y → -y); frame coordinates, topped out, mm.

| point | value | source |
|---|---|---|
| footpeg centre | (0, 143, -71); peg 57 wide (fore-aft) × 85 long | x, z photo ±5; y and size [typical, confirm] |
| grip centre | (402, 348, 769); grip 130 long, 32 dia | x, z photo ±8; y from the 825 mm overall width [manual] |
| bar width | 825 | [manual] overall width |
| bar clamp on the top clamp | (441, 0, 696) | photo ±8 |
| bar rise / sweep (side view) | 73 / 39 | derived from the two points |
| seat top line, rear → tank | (-437, 487) (-127, 489) (120, 490) (292, 538) | photo ±5 |
| knee width at the shrouds / shroud max | 290 / 350 | top photo ±10 % |
| knee contact centre | (300, 145, 500) | photo ±20 [typical, confirm] |

The bars, clamp and grips turn with the steering: `SteerPoint(chassis, point,
steer)` rotates a point about the steering axis (20° left moves the left grip
from (402, 348, 769) to (295, 328, 716)).

---

## 10. The interface the multibody calls

```cpp
FChassisSpec Spec;                                  // defaults = the 2027 YZ250F
FChassis C = BuildChassis(Spec);                    // once

// Front: the axle slides up the steering axis
FVec2 FrontAxleAt(const FChassis&, double ForkTravelM);
// Rear: the axle swings about the pivot
FVec2 RearAxleAt(const FChassis&, double RearWheelTravelM);
double RotationAtWheelTravel(const FRearLinkage&, double WheelTravelM);
// Full linkage state at a swingarm rotation / wheel travel / shock stroke:
FRearState SolveRearAtRotation(const FRearLinkage&, double Psi);
FRearState SolveRearAtWheelTravel(const FRearLinkage&, double W);
FRearState SolveRearAtShockStroke(const FRearLinkage&, double S);
//   -> RearAxle, RelayPivot, RodPin, ShockEye, ShockLengthM, ShockStrokeM,
//      LeverageRatio, StrokeRatePerRad (ds/dpsi), WheelRatePerRad (dW/dpsi),
//      RelayOmegaPerSwing, RodOmegaPerSwing, TransmissionAngleRad, bValid
double WheelForceN(const FRearState&, double ShockForceN);     // F / LR at the axle
double WheelRateNPerM(const FRearState&, double ShockRateNPerM); // k / LR^2

// Stand it on flat ground (pitch, pivot height, contact patches, rake, trail):
FGroundPose PlaceOnGround(const FChassis&, double ForkTravelM, double RearWheelTravelM
                          [, double FrontRadiusM, double RearRadiusM]);
FVec2 FrameToGround(const FGroundPose&, FVec2);  FVec2 GroundToFrame(const FGroundPose&, FVec2);
FVec3 SteerPoint(const FChassis&, FVec3 StraightAhead, double SteerRad);

// Masses
std::vector<FMassItem> ReferenceBikeParts(const FChassis&, const FBikeMassSpec&);
FBikeMassProps ComputeBikeMass(const FChassis&, parts, ForkTravel, RearTravel); // per-body mass, CoG, Iyy
FRiderPose PoseRider(const FChassis&, const FRiderSpec&, ERiderPosture);
FSteeringInertia SteeringAxisInertia(...);

// Statics
FSagResult SolveSag(const FChassis&, parts, const FRiderPose* rider,
                    FForceOfTravel ShockForceOfStroke, FForceOfTravel ForkForceOfTravel);
FAntiSquat AntiSquatAt(const FChassis&, ForkTravel, RearTravel, CoGHeightM, FrontTeeth, RearTeeth);
FChainLine ChainTopRun(const FChassis&, RearTravel, FrontTeeth, RearTeeth);
```

For the multibody's rear: the shock's force on the swingarm is the generalised
force `F_shock × StrokeRatePerRad` about the pivot; the relay arm's and rod's
angular rates per unit swingarm rate are in `FRearState` for their inertia.
All of these are pure functions of their arguments (README rule 8).

---

## 11. To confirm

In order of how much they move the answers:

1. **Shock stroke** (137 mm, Öhlins metal-to-metal). The sag bench says 132
   mm fits Yamaha's window and the testers' settings better. Measure the KYB
   shock (eye to eye extended and on its bump stop), or find KYB data.
2. **Relay pivot R and rod frame mount F** (photo ±4 mm). They set the bottom
   of the leverage curve and how close the linkage runs to toggle (145° at
   full travel, Norton's guideline 140°). A measured bike, or a tuner's
   published leverage curve for the 2025-27 linkage (relay arm D02-2217A, rod
   BR9-2217F), would pin them.
3. **Shock top mount T**: solved, not seen. Fixed once the stroke is known
   (or measure it directly and set `bSolveShockTopMount = false`).
4. **Rider mass and posture** (80 kg in gear, 1.78 m, seated hip 0.05 m
   behind the pivot). Race sag moves 0.6 mm per kg.
5. **Part masses** in §6 (engine 27 kg, frame 10 kg, swingarm 4.6 kg, fork
   uppers 5.8 kg, wheels 7.7 / 10.4 kg, shock 4.2 kg): each [typical,
   confirm]. The CoG height (636 mm) depends mostly on the engine's.
6. **Countershaft position** (71, -5) mm ±8 and **chain slider radius** 34 mm
   ±6: set whether the chain rides the slider at sag, which decides whether
   countershaft gearing changes anti-squat there.
7. **Triple-clamp offset** 25 mm (and so the 25.4 mm axle-bracket offset).
8. **Fork spring preload** 5 mm per leg (front sag only).
9. **The geometry convention**: Yamaha's 27.0° / 120 mm / 1480 mm assumed
   read at static sag, unladen. If they are read topped out, the axis angle
   in the frame becomes 27.0° (now 26.74°) and the trail at static sag 122 mm.
10. Steering lock 43° (2015 manual), peg lateral position and size, knee
    contact centre.

---

## Sources

- Yamaha 2027 YZ250F Owner's Service Manual, via `docs/bike/Reference250.md`
  (page citations there); 2015 YZ250F Owner's Service Manual (ManualsLib
  1161347): chassis torque table p. 60 (joint names), shock travel 132.0 mm
  and spring data p. 53, sag ("sunken length") p. 350.
- Photos: Cycle News, 2027 Yamaha YZ250F first look gallery,
  https://www.cyclenews.com/2026/08/article/2027-yamaha-yz250f-first-look-and-specs/
  (yz.jpg side view, yz4.jpg left side, yztop.jpg top view, shock.jpg).
- Connecting rod 142 mm and 466 g: Luxon MX adjustable link,
  https://www.luxonmx.com/product-luxon-yamaha-suspension-link.html
- Race Tech / DMS ShockClock "Help 8 Leverage Ratio" (definition of leverage
  ratio and % rise in rate; '04 YZ250 33 %, KX250F 15 %),
  https://racetech.com/wp-content/uploads/Help-8-Leverage-Ratio.pdf
- Restackor, link ratio: https://restackor.com/physics/response/link-ratio
- KX450F leverage forum measurement: ThumperTalk "09 KX450F linkage ratio".
- JBI spring charts and sag/preload, 2025-26 YZ250F:
  https://www.ridejbi.com/2025-2026-yamaha-yz250f/
- datamc, anti-squat geometry:
  https://www.datamc.org/data-acquisition/suspension-data-analysis/anti-squat-geometry/
- V. Cossalter, *Motorcycle Dynamics* (steering geometry, kinematic steer,
  normal trail); T. Foale, *Motorcycle Handling and Chassis Design*
  (anti-squat construction, anti-dive).
- R. L. Norton, *Design of Machinery* (transmission angle 40-140°).
- D. A. Winter, *Biomechanics and Motor Control of Human Movement*, 4th ed.,
  2009, Table 4.1 and Fig. 4.1 (segment masses, lengths, centres, radii of gyration).
- Honda CRF250R cross-checks (weight distribution, swingarm length, rake and
  trail) and KTM 250 SX-F (fork length, static sag): Reference250 cross-check
  table and its sources.
