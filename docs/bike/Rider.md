# The rider: a real person on a real bike

*Started 2026-12-20. Code: `Source/BikeLab/Bike/Rider/` (staging). Benches:
`python Tools/BikeBench/bench.py --only Rider all` (48 checks, all passing).
The bike side of every interface: `docs/bike/README.md`, `Chassis.md`.*

Alex: "really build this rider as a real person, develop the bones the body
etc around real physics and get it working on the weight distribution and
other things that complement exactly just a real world rider would with a
real dirt bike. This should also cover the weight rider to bike ratio as well
as the compounding of how inertia works in motocross with the rider and the
bike."

The rider is built the way the dirt and the bike are built: no number is
tuned by eye. He is sixteen rigid bones with the masses and inertias of a
measured human body, joints that bend as far as real joints bend, muscles as
strong and as quick as a real rider's, and he touches the bike only through
his boots, hands, seat and knees. Everything he does to the bike (weight on
the pegs, pulling on the bars, body English in the air) is a force at one of
those contacts, and the bike pushes back with exactly the opposite force.

---

## 1. What is built, in one table

| Part | File | What it is |
|---|---|---|
| Shared solver | `RiderMultibody.*`, `RiderMath.*` | Featherstone articulated-body dynamics for a forest of trees (rider and bike in one system), RK4, floating / prescribed / ball / hinge / sliding joints. Shared with the bike (README rule 8). |
| Body | `RiderBody.*` | 16 segments from de Leva (1996), riding gear on the right segments, every joint's range and strength from published data. |
| Contacts | `RiderContacts.*` | Boot sole on the footpegs, gloves on the grips (with the throttle sleeve), buttocks on the seat, knees on the shrouds. Compliant, with stick-slip friction. |
| Muscles | `RiderMuscles.*` | Joint stiffness, damping and strength per anatomical axis; passive tissue past the range of motion. |
| Brain | `RiderControl.*` | Gamepad to intent to posture plan, inverse kinematics, feed-forward, balance, controls in the bike's units. |
| System | `RiderSystem.*` | The one object the bike talks to: `Attach`, `PlaceOnBike`, `StageForces` (pure), `EndSubstep`. |
| Interface | `RiderBikeInterface.h` | Touch points (the Chassis area's measured 2027 YZ250F), control outputs, which bodies are touched. |
| Test rig | `RiderRig.*` | The whole YZ250F as one body (Chassis mass model), held, shaken, or thrown. |

---

## 2. The body

### 2.1 Who he is

A competitive motocross rider: **1.75 m, 72.0 kg, 25 years old** (nude).
Pooled mean of three measured samples, n = 26 [measured]:

| Sample | n | Age | Stature | Mass | Source |
|---|---|---|---|---|---|
| Finnish A-level | 7 | 23 | 180 cm | 72 kg | Konttinen, MSc thesis, Jyväskylä 2005 |
| Elite international MX | 10 | 28.3 | 169.8 cm | 71.1 kg (14.9 % fat) | Ascensão et al., Br J Sports Med 2007 |
| Brazilian state level | 9 | 22.7 | 174.3 cm | 72.2 kg | Simões et al., Asian J Sports Med 2016 |

Every segment length scales with stature and every mass with body mass, so
`FRiderSpec` makes any rider from two numbers.

### 2.2 The bones (de Leva 1996, Table 4, males; every value checked against the paper)

| Segment | Endpoints | Length (ref.) | Mass % | CoM % | r sag / trans / long % |
|---|---|---|---|---|---|
| Head + neck | VERT-CERV | 242.9 mm | 6.94 | 50.02 | 30.3 / 31.5 / 26.1 |
| Upper trunk (thorax) | CERV-XYPH | 242.1 | 15.96 | 50.66 | 50.5 / 32.0 / 46.5 |
| Mid trunk (abdomen) | XYPH-OMPH | 215.5 | 16.33 | 45.02 | 48.2 / 38.3 / 46.8 |
| Lower trunk (pelvis) | OMPH-MIDH | 145.7 | 11.17 | 61.15 | 61.5 / 55.1 / 58.7 |
| Upper arm | SJC-EJC | 281.7 | 2.71 | 57.72 | 28.5 / 26.9 / 15.8 |
| Forearm | EJC-WJC | 268.9 | 1.62 | 45.74 | 27.6 / 26.5 / 12.1 |
| Hand | WJC-MET3 | 86.2 | 0.61 | 79.00 | 62.8 / 51.3 / 40.1 |
| Thigh | HJC-KJC | 422.2 | 14.16 | 40.95 | 32.9 / 32.9 / 14.9 |
| Shank | KJC-LMAL | 434.0 | 4.33 | 44.59 | 25.5 / 24.9 / 10.3 |
| Foot | HEEL-TTIP | 258.1 | 1.37 | 44.15 | 25.7 / 24.5 / 12.4 |

Reference man 1741 mm, 73.0 kg. de Leva's trunk and head lengths are
straight lines between landmarks that are not on one vertical (cervicale sits
behind the neck); stacked vertically they overshoot the stature by 1.7 %, so
their vertical spacing is scaled to land the vertex at the stature [derived].

Geometry de Leva does not give:

| Quantity | Value | Source |
|---|---|---|
| Ankle (lateral malleolus) height | 0.0415 H | ANSUR II 72.9 / 1756 mm [measured] |
| Hip joint centres apart | 0.108 H | Hara et al. 2016 HJC regression on de Leva's 255.7 mm inter-ASIS [derived] |
| Ball of foot from heel | 74.1 % of foot length | ANSUR II 200.9 / 271.2 mm [derived] |
| Glenohumeral centres apart | 0.192 H | biacromial 0.237 H (ANSUR II) less 39 mm a side [typical, confirm] |
| Glenohumeral height | 0.800 H | acromion less 34.5 mm (de Leva Table 2) [typical, confirm] |

**Checked against living people** (bench `riderbody`): standing CoM at
**0.567 of stature** (0.567 reported for males [secondary]). Standing inertia
about the CoM: roll 11.8, pitch 11.2, yaw 0.93 kg m²; the Santschi, DuBois &
Omoto (1963) regression on 66 living men gives 12.3, 11.0 and 1.18 for this
stature and mass. Pitch and roll are within 4 %. Yaw is 21 % low because the
arms hang at the shoulder joints instead of clear of the trunk; yaw barely
matters on a bike.

### 2.3 What he wears: 9.1 kg

| Item | Mass | Segment | Source |
|---|---|---|---|
| Helmet, Fox V3 RS size M | 1.27 kg | head | Fox size table [catalogue] |
| Goggles, 100% Armega | 0.20 | head | BikeRadar 2024 [measured] |
| Neck brace, Leatt GPX 5.5 | 0.79 | thorax | retailers [secondary] |
| Chest protector, Leatt 4.5 Evo | 1.05 | thorax | [catalogue] |
| Jersey, Leatt 5.5 UltraWeld | 0.18 | thorax | [secondary] |
| Pants, Leatt 5.5 IKS size L | 0.66 | pelvis and thighs | [catalogue] |
| Gloves | 0.06 | hands | MTB glove substitute [typical, confirm] |
| Knee braces, Asterisk Carbon Cell 1 | 2 x 0.454 | thigh and shank | Keefer, PulpMX 2019 [measured] |
| Boots, Alpinestars Tech 10 US 10 | 2 x 2.0 | foot and shank | RIDE Adventures 2022, MXstore [measured] |

All-up he is **81.1 kg**; 4 kg of it is on his feet.

### 2.4 Joints: range of motion

Ball joints (shoulders, wrists, hips, ankles, two spine joints, neck) have
three anatomical axes; elbows and knees are hinges. Ranges, in degrees:

| Joint | Axes and range | Source |
|---|---|---|
| Hip | flexion -17.4..130.4, abduction -25.6..40.5, internal rotation -44.2..44.4 | Soucie 2011; Boone & Azen 1979 |
| Knee | flexion -1.0..137.7 | Soucie 2011 |
| Ankle, bare | dorsiflexion -54.6..12.7, inversion -19.2..36.2 | Soucie 2011; Boone & Azen 1979 |
| Ankle, in MX boots | dorsiflexion -25..10, inversion -8..8 | no maker publishes hinge stops [typical, confirm] |
| Shoulder | flexion -61.5..168.8, abduction -30..181, internal rotation -71.5..108.6 | Soucie 2011; NASA-STD-3000 5-95th mid |
| Elbow | flexion -0.8..144.6 | Soucie 2011 |
| Wrist + forearm | flexion -59.1..78.2, radial deviation -33.3..26.8, pronation -85..76.9 (from neutral) | NASA-STD-3000; Soucie 2011 |
| Spine (each of 2 joints) | flexion -21..47, lateral bend +-20.5, rotation +-13.5 | Troke 2005 lumbar + Pan 2018 thoracic, split [derived] |
| Neck | flexion +-45, lateral bend +-45, rotation +-80 | 38 CFR 4.71a normal cervical range |

How the three angles are read off a joint matters more than it sounds. The
hip, spine, neck, wrist and ankle use the clinical Euler sequence (flexion,
then ab/adduction, then rotation). The **shoulder uses swing-twist**: an
elbows-up rider lives near 90 deg of abduction, exactly where the Euler
sequence breaks down, and the first version of the rider blew up there. The
forearm's rotation is measured from **neutral (thumb up)**, as the clinical
ranges are: measured from the anatomical position, a palm-down grip sits more
than 100 deg round and wrapped past 180 deg, and the hand span on the bar.

### 2.5 Joints: strength

Hip, knee and ankle use the measured torque surfaces of Anderson, Madigan &
Nussbaum (2007), young men, exactly as fitted: torque falls with speed and
depends on angle, so a straight knee is weak and one bent 65 deg is at its
strongest.

    T = C1 m g h cos(C2 (theta - C3)) [2 C4 C5 + w (C5 - 3 C4)] / [2 C4 C5 + w (2 C5 - 4 C4)]

| Exertion | Peak (this rider) | Source |
|---|---|---|
| Knee extension / flexion | 201 / 107 N m | Anderson 2007 |
| Hip extension / flexion | 199 / 140 N m | Anderson 2007 |
| Plantarflexion / dorsiflexion | 117 / 41 N m | Anderson 2007 |
| Trunk extension / flexion | 241 / 169 N m | Anders 2026 [measured] / 0.7 x (Smidt 1983) [secondary] |
| Neck extension / flexion / lateral / rotation | 52 / 30 / 36 / 15 N m | Vasavada, Li & Delp 2001 |
| Shoulder abduction / adduction | 60 / 77 N m | Harbo 2012 |
| Elbow flexion / extension | 50 / 43 N m | Harbo 2012 |
| Wrist flexion / extension | 25 / 11 N m | Harbo 2012 |
| Grip (squeeze) | 479 N | Dodds et al. 2014, men aged 25 |

The rest (shoulder flexion and rotation, hip ab/adduction and rotation,
forearm rotation magnitudes, trunk lateral bend and rotation) are
`[typical, confirm]` and listed in section 9. Elsewhere speed dependence is
Hill's hyperbola (a/F0 = 0.25) with an eccentric ceiling of 1.4 (Thelen 2003).

---

## 3. Touching the bike

The touch points are the Chassis area's, measured off the 2027 YZ250F launch
photo (`Chassis/TouchPoints.h`, `Chassis.md` 9), in the frame-body frame
(pivot origin, x forward, y left, z up):

| Point | Where | Contact |
|---|---|---|
| Footpegs | under the pivot, 71 mm below, 143 mm out; 57 x 85 mm cleated plate | 6 sample points on the plate against the boot sole: 150 kN/m in all (in-vivo foot pad, Aerts 1995), friction 1.0 with stick-slip |
| Grips | 825 mm bar, 130 mm grips, on the steering body | radial 30 kN/m held by the fingers up to 2 x squeeze, slides along the bar past friction, keeps the hand aligned with the bar; the right grip is the throttle sleeve |
| Seat | flat top 489 mm above the pivot, 220 mm wide | a sphere under each ischial tuberosity: 20 kN/m and 650 N s/m a side, the seated body's own stiffness and damping (Toward & Griffin 2010) |
| Knees | 290 mm across the bodywork | a sphere on each medial knee + brace: 30 kN/m |

Rules every contact follows (README rule 8): forces are pure functions of the
stage state; each acts at **one world point on both bodies** (a pair of equal
forces at two points is a torque, which the solver bench caught); anchors and
throttle references move once per substep.

**The legs go round the bike.** The knee is placed on the circle of possible
knee positions where its inside surface just meets the 290 mm bodywork. The
boot sits flat on the peg unless the ankle (and the boot's hinge stop) cannot
bend that far. Then it tips toes-down onto the peg's front edge, or turns or
rolls on the peg. That is what a seated rider's feet do, and the first
version, which kept the boot flat, overloaded the pegs at 6 kN.

**The arms choose their elbows.** The elbow can sit anywhere on a circle;
people choose the place that keeps the shoulder and wrist comfortably inside
their ranges, and riders carry their elbows up. The planner searches the
circle for the least discomfort (each angle's distance from the middle of its
range, to the 4th power, plus a reward for elbow height).

---

## 4. Muscles and nerves

Per anatomical axis of every joint (Hogan 1984 impedance; Feldman's
equilibrium point):

    Q = clamp( K (a* - a) - B a' + Q_ff + Q_adapt , strength at this angle and speed ) + Q_passive

| Term | Model | Number | Source |
|---|---|---|---|
| K, stiffness | rises with the torque the muscles carry: K = kappa x act x (T+ + T-) | kappa = 18 rad^-1 | Loram & Lakie 2002 (0.91 m g h ankle stiffness standing) and Weiss, Hunter & Kearney 1988 (K proportional to torque) [derived] |
| act, effort | EMG of A-level MX riders, flat ride | legs 8 % standing / 4 % seated; arms 29 % / 16 % | Konttinen 2005 [measured] |
| B, damping | slope of the measured force-velocity curve x the torque each side carries, plus the short-latency reflex (R1, 20-45 ms) as 0.03 s x K | 0.03 s | Pruszynski 2009 (latency); gain [calibrated, confirm], section 6.3 |
| Activation | first order | 15 ms up, 50 ms down | Thelen 2003 (OpenSim) |
| Q_ff | holding the body up and pushing the bars: static loads of the planned pose, felt gravity | | derived |
| Q_adapt | slow postural adaptation | 1.5 s | [typical, confirm]; 0.4 s drove a growing sway |
| Q_passive | ligaments past the range, exponential | mean strength 15 deg past the range | [typical, confirm] |
| Senses | felt gravity (vestibular), delayed | 100 ms | Pruszynski 2009 R3 75-105 ms |
| Balance | under acceleration the CoM moves forward by h a / g | | statics |

**A numerical limit, stated plainly.** A hand's muscle damping over its own
inertia is a 0.4 ms time constant. That is shorter than the 1.04 ms step
(960 Hz), and no explicit integrator can follow it. Damping is therefore
capped at 0.5 x I / step, where I is the lighter segment at the joint. Every
motion slower than the step is unchanged; the hand simply cannot ring at
480 Hz. Without the cap, the hands vibrated at the step rate and a braced
pelvis fluttered between the hips and the spine.

---

## 5. The controls: a standard two-stick pad

The pad never moves the body. It sets the rider's intent, and his muscles do
the rest, as fast as they can, which is not instantly. Standing up takes
0.35 s.

| Input | What the rider does | Output to the bike |
|---|---|---|
| Left stick X | steers: pushes one grip, pulls the other (6 cm of hand travel, 80 N per grip) | through the grips |
| Left stick Y | pushes the bars away / pulls them in (12 cm of arm travel, the whole body follows) | through the grips |
| Right stick Y | hips forward over the tank / back over the fender | through pegs, seat, grips |
| Right stick X | body lean left / right, weighting a peg | through pegs, seat |
| RT | twists the throttle: the right wrist rolls the throttle sleeve | `ThrottleTwistRad`, the hand's real roll on the bar |
| LT | front brake: finger force on the lever, up to 120 N | `FrontBrakeLeverForceN` |
| LB | rear brake: boot force on the pedal, up to 350 N, 0.1 s ramp | `RearBrakePedalForceN` |
| RB | clutch lever, up to 100 N | `ClutchLeverForceN` |
| A / X | shift up / down with the left boot | `ShiftEvent`, `ShiftBootForceN` |
| B | sit / stand | |
| Y | brace: tense every muscle group (landings), grip at 60 % | |

Forces and hand travel are `[typical, confirm]`. The mapping is a struct
(`FPadMapping`) and can be remapped. Steering is a bar torque, not a lean
command. The rider's balance skill (countersteering to hold a lean) needs
the bike's steering and tyres, and arrives with the bike's B3 stage.

---

## 6. What the benches measure

### 6.1 Where his weight goes (bench `riderstatic`, bike held level, 4 s settled)

Share of his 795 N weight at each contact; the rest of the table is printed
by the bench.

| Posture | Pegs | Seat | Grips | Rider CoM above ground | Axle split with rider |
|---|---|---|---|---|---|
| Seated | 23.6 % | 61.2 % | 16.1 % | 1.219 m | 47.0 % front |
| Standing | 88.6 % | 0 | 11.2 % | 1.379 m | 46.1 % front |
| Attack (hips back, braced) | 95.5 % | 0 | 4.4 % | 1.382 m | 44.1 % front |
| Standing, hips forward | 72.6 % | 0 | 27.4 % | 1.367 m | 48.6 % front |

The bike alone is 47.9 % front (Chassis mass model). For the Chassis sag
bench, the rider's loads on the bike per posture are `FRiderSystem::Loads()`:
peg, seat, grip and knee forces, his CoM in frame coords and his inertia.

### 6.2 Rider to bike: the ratio and the compounding of inertia

The rider is **43.1 % of the moving mass** (81.1 of 188.1 kg). A car's
driver is about 5 %; a motorcycle's rider is part of the vehicle. The
compounding, from the bench numbers (frame coords, bike CoM (0.154, 0.140) m,
pitch inertia 25.1 kg m², Chassis):

| | Combined CoM above ground | Combined pitch inertia about it |
|---|---|---|
| Bike alone | 0.661 m | 25.1 kg m² |
| Bike + rider seated (rider: CoM z 0.698, own pitch 10.9) | 0.901 m | **50.4 kg m²** |
| Bike + rider standing (rider: CoM z 0.858, own pitch 13.6) | 0.970 m | **62.8 kg m²** |

Most of the jump is the parallel-axis term: the rider's mass rides 0.5 to
0.7 m above the bike's CoM. Standing up raises the combined CoM 6.9 cm and
the pitch inertia 25 %. That is why standing riders are slower to pitch and
quicker to pivot the bike under them.

That table holds only when the rider is rigid with the bike, and he is not.
He is a mass on muscle springs, so the inertia the bike feels depends on how
fast it is moved (bench `ridershaker`, bike shaken vertically at 1 m/s² rms):

| Hz | 1 | 2 | 3 | 4 | 5 | 6 | 8 |
|---|---|---|---|---|---|---|---|
| Standing, apparent mass / his mass | 1.09 | 1.30 | 1.91 | 2.56 | **2.75** | 1.66 | 0.43 |
| Seated | 1.04 | 1.20 | 1.40 | **1.57** | 1.55 | 1.24 | 0.74 |

Below about 1.5 Hz he moves with the bike and adds his whole mass. Near 4 to
5 Hz his legs resonate, and the bike feels up to 2.75 times his mass. Above
about 7 Hz he is isolated: the bike moves under him and feels less than half
his mass. That is the rider as the first suspension. Published human data:
seated resonance 3.9 Hz at this vibration level (Toward & Griffin 2010; the
fit's damping, 0.4 of critical, predicts a peak of about 1.5). Standing:
5.5 Hz with straight legs, 2.75 Hz with bent ones (Matsumoto & Griffin
1998 [secondary]).

### 6.3 Body English in the air (bench `riderair`)

Bike and rider thrown together at rest, 0.4 s of neutral flight, then 0.6 s
of one action. The only forces between them are the contacts:

| Action | Bike pitch | Angular momentum drift | Peak grip force |
|---|---|---|---|
| Push the bars away | **7.3 deg nose down** | 3.7e-4 kg m²/s | 160 N |
| Pull the bars in | **12.9 deg nose up** | 1.7e-4 | 167 N |
| Hips back | 3.8 deg nose down | 1.9e-4 | 119 N |
| Hips forward | 8.3 deg nose up | 1.4e-4 | 114 N |

Push nose-down and pull nose-up is motocross technique. The hip-shift
results are what the physics gives; they still need comparing with riders.
The drift is about 0.001 % of the momentum the bike and rider exchange.

### 6.4 The solver (bench `ridermb`)

Compound pendulum to 5e-7 % of theory; a bead on a spun rod (sliding joint)
to 3e-11 % of r0 cosh(wt); a free-falling spinning chain: RK4 holds energy to
5e-8 %. Semi-implicit Euler, the bike's first plan, gains 30 % in a second
and makes 0.8 kg m/s of momentum from nothing, so the bike moved to RK4. A
"falling cat" turns itself 45 deg at zero angular momentum: the physics of
body English.

---

## 7. How the bike uses it

    int RiderFirst = MB.Append(Rider.Model.Body.Bodies);
    Rider.Attach(RiderFirst, Link, 1.0 / 960.0);        // frame and steering body indices
    Rider.PlaceOnBike(MB, State, Kin, Intent, Gravity); // once
    // every RK4 stage, inside the bike's IMultibodyForces::Forces:
    Rider.StageForces(MB, Stage, StageKin, Weight, Tau, Fext);
    // every substep, after IntegrateRK4 and ForwardKinematics:
    Rider.EndSubstep(MB, State, Kin, Pad, Gravity, Dt);
    // Rider.Plan.Controls: lever, pedal, throttle twist, clutch, shift

`FBikeLink` names the frame body and the steering body and where the
steering frame (origin at the top clamp, z up the steering axis) sits in the
steering body.

---

## 8. Known limits and open work

1. **The standing rider is under-damped.** His peak apparent mass is 2.75 x
   at 5 Hz; people standing probably peak nearer 1.5 to 2 (not yet verified).
   The reflex gain (0.03 s) is calibrated on the seated case, which matches.
   Soft tissue and organs ("wobbling masses") damp real bodies, and rigid
   segments cannot. Candidates: a wobbling-mass model, or a reflex measured
   on its own.
2. **No delayed sway feedback.** A 100 ms CoM-velocity balance loop was
   built (`SwayDampS`). It is switched off because it rang at 2.5 Hz under
   vertical vibration. Standing sway now decays on muscle and reflex damping
   alone, and takes about 4 s.
3. **Brace is capped at 25 % co-contraction.** At 45 % the trunk muscles
   saturate and the trunk falls into a limit cycle. Konttinen's landing EMG
   reaches 66-91 % for arms and grip, so a real brace is stronger than ours.
4. **The forearm's rotation is lumped at the wrist**, applied after flexion
   instead of before it. The error is small at riding angles (about 15 deg
   of rotation from neutral).
5. **No balance skill on the bars yet.** Steering is a direct bar torque.
   Holding a lean needs the bike's steering geometry and tyres (B3).
6. **Not yet built:** arm pump (grip fatigue: Frey Law & Avin 2010,
   endurance = 33.55 f^-1.61 s, ready to use), the inside leg out and foot
   dabs, the body hitting the ground in a crash, and the Unreal side
   (gamepad through raw keys, drawing the skeleton). The rider enters the
   game with the bike's multibody.

## 9. Numbers to confirm

1. Grip and palm stiffness (ISO 10068:2012 Annexes B-D, behind a paywall); the
   pull-off force per newton of squeeze; the throttle return torque and full
   twist (the bike will supply these two).
2. MX boot ankle hinge stops (no maker publishes them); boot sole thickness.
3. Footpeg lateral position (Chassis: typical); seat foam stiffness (the
   seat uses the body's own fit).
4. Shoulder joint centre width and height; heel position behind the ankle.
5. Strengths: shoulder flexion and rotation, hip ab/adduction and rotation,
   forearm rotation (magnitude), trunk lateral bend and rotation.
6. Riding style: knee and trunk angles standing and seated (the only motion
   capture found reports % of range: Ostermeier et al., KTM, AHFE 2024),
   seated hip position on the seat, how much of the weight the seat carries.
7. Lever, pedal and hand-travel forces for the pad mapping.
8. The reflex damping gain; standing apparent-mass peak (Matsumoto & Griffin
   1998 full text).

## Sources

- de Leva P. 1996, J Biomech 29(9):1223-1230 (segment parameters, Tables 2-4)
- Konttinen T. 2005, MSc thesis, University of Jyväskylä (MX rider size, EMG, landing forces)
- Ascensão A. et al. 2007, Br J Sports Med (doi 10.1136/bjsm.2006.031591); Simões et al. 2016, Asian J Sports Med
- ANSUR II 2012 public data (US Army anthropometric survey)
- Hara R. et al. 2016, Sci Rep 6:37707 (hip joint centres)
- Soucie J.M. et al. 2011, Haemophilia 17:500 (CDC normal range of motion); Boone & Azen 1979; NASA-STD-3000 / FAA HFDS 2003 Ch. 14; 38 CFR 4.71a; Troke M. et al. 2005, Man Ther 10:198; Pan F. et al. 2018, J Biomech 78:21
- Anderson D.E., Madigan M.L., Nussbaum M.A. 2007, J Biomech 40:3105 (torque surfaces)
- Harbo T. et al. 2012, Eur J Appl Physiol 112:267; Vasavada A.N. et al. 2001, Spine 26:1904; Anders C. et al. 2026, J Funct Morphol Kinesiol 11(2):212; Askew 1987, Clin Orthop 222:261
- Dodds R.M. et al. 2014, PLoS One 9:e113637 (grip); Frey Law L.A. & Avin K.G. 2010, Ergonomics 53:109 (endurance)
- Thelen D.G. 2003, J Biomech Eng 125:70 (activation, force-velocity, OpenSim defaults)
- Pruszynski J.A. et al. 2009, J Neurophysiol 102:992 (reflex latencies); Woods D.L. et al. 2015 (reaction time)
- Loram I.D. & Lakie M. 2002, J Physiol 545:1041; Weiss P.L., Hunter I.W. & Kearney R.E. 1988, J Biomech 21:539 (joint stiffness)
- Matsumoto Y. & Griffin M.J. 1998, J Sound Vib 212:85; Fairley T.E. & Griffin M.J. 1989, J Biomech 22:81; Toward M.G.R. & Griffin M.J. 2010, Ind Health 48:654 (apparent mass)
- Santschi W.R., DuBois J. & Omoto C. 1963, AMRL-TDR-63-36, via Hay 1974 (whole-body inertia)
- Aerts P. et al. 1995, J Biomech 28:1299 (heel pad)
- Gear: Fox Racing, BikeRadar 2024, Leatt and retailer listings, Keefer / PulpMX 2019, RIDE Adventures 2022, MXstore AU
- Hogan N. 1984 (impedance control); Featherstone R. 2008, Rigid Body Dynamics Algorithms
