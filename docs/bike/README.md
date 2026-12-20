# The bike library: how the parts are built

*Phase 2, started 2026-12-20. Plan and physics overview: `docs/BikeEngineering.md`.
The machine every number comes from: `docs/bike/Reference250.md`.*

The bike is built the way the dirt was built: each part is a physics model made
from real dimensions and materials, checked by a test that compares what the
model does with what the real part is published to do. Nothing is tuned by eye.

## Where things live

Each area is a folder `Bike/<Area>/`, either in `Source/BikeLab/` (staging,
outside the game build) or in `Source/DaDirt/` (built into the game).

| area | where it is now | what is in it | doc |
|---|---|---|---|
| `Common` | game | units, constants, the bench registry, small helpers | this file |
| `Chassis` | game | geometry: frame, steering head (rake, offset, trail), swingarm, rear linkage and its leverage ratio, sag, anti-squat, masses and the centre of gravity, the rider's touch points | `Chassis.md` |
| `Suspension` | game | fork and shock as units: springs (coil, air), damper hydraulics (shim stacks, bleeds, check valves, oil, gas reservoir), bottoming, friction, oil heat | `Suspension.md` |
| `Wheel` | game | wheels and brakes: rim, spokes, hub, bearings, axle, wheel mass and inertia, tyre carcass and profile, hydraulic disc brakes and their heat | `Wheel.md` |
| `Engine` | staging | powertrain: engine (crank, piston, combustion cycle, friction, inertia, throttle), primary drive, clutch, gearbox, chain and sprockets | `Engine.md` |
| `Rider` | game | the rider's body, muscles and contacts, and the shared multibody solver | `Rider.md` |
| `Source/DaDirt/Bike/*.cpp` (no subfolder) | game | the Unreal glue only: `BikeBenchCommand.cpp` (`DaDirt.Bench`) | |
| `Tools/BikeBench/` | | the standalone bench runner; `Tools/BikeBenches.txt` runs the game's benches in a `-DirtScript` run | |

The benches give identical numbers inside and outside the game (checked
2026-12-20: every printed line of the 20 integrated benches matched; with the
rider in, 25 benches and 212 checks pass in a `-game` run of `Tools/BikeBenches.txt`).

**Why `BikeLab`.** Unreal's build compiles every .cpp under `Source/DaDirt/`,
so a half-written part there breaks the game build for everyone. Parts are
written and benched in `Source/BikeLab/Bike/`, which belongs to no Unreal
module; a part moves to `Source/DaDirt/Bike/` (same relative path) once it
also compiles under Unreal's build. Includes are written `"Bike/Common/BikeCommon.h"`
so they survive the move.

## Rules every part follows

1. **Plain C++20, no Unreal headers** under `Bike/<Area>/`. Standard library only
   (`<cmath>`, `<vector>`, `<array>`, `<algorithm>`, `<functional>`). No
   exceptions thrown, no RTTI, no globals that change, no allocation in a
   per-step function, no random numbers. Deterministic: the same inputs give
   the same bits, at any frame rate.
2. **Namespace `DaBike`**, one nested namespace per area (`DaBike::Engine`,
   `DaBike::Suspension`, `DaBike::Chassis`, `DaBike::Wheel`). Unreal style names
   (PascalCase, `F` for structs, `b` for bools). Helpers go in a named
   namespace, never an anonymous one or a file-level `static` with a common
   name: Unreal's unity build pastes several .cpp files into one, and two
   helpers called `Lerp` then collide. Never `using namespace` at file scope.
   Never name anything `PI`, `check`, `verify`, `ensure`, `TEXT`, `DELTA`,
   `INDEX_NONE` or another Unreal macro (the bench build traps these).
3. **SI units inside** (m, kg, s, N, Pa, J, W, rad, K). Convert with the
   constants in `BikeCommon.h`. A name carries its unit when it is not SI or
   could be misread: `BoreM`, `RateNPerM`, `OilTempK`, `SpeedRpm`.
4. **Spec, derived, state.** Each part has
   - a `...Spec` struct: the part as built, plain data, defaulting to the
     reference 250, every field commented with its source and confidence tag
     from `Reference250.md` (`[manual]`, `[measured]`, `[catalogue]`,
     `[derived]`, `[typical, confirm]`). It also holds the dimensions someone
     would need to *draw* the part (diameters, lengths, thicknesses): the 3D bike
     (BikeEngineering.md B6) is built from these same structs;
   - derived quantities computed once from the spec (a rate, an inertia, a
     table);
   - a `...State` struct for what changes while riding (a temperature, a gas
     pressure, a crank angle), advanced by an explicit `Step(State, inputs, Dt)`;
   - force and torque functions that take the kinematics as arguments and
     return a breakdown, not one number (spring N, damping N, friction N,
     total N), so the status line and the benches can show where a force came
     from.
5. **Sign conventions.** Suspension travel is 0 at full extension and positive
   into compression; velocity is positive compressing; a suspension force is
   positive pushing the ends apart. Side-view geometry is x forward, z up,
   metres; the chassis doc states its origin. Angles in radians inside, degrees
   only in printed output. Wheel spin positive rolling forward.
6. **No magic numbers.** A number is a dimension or property of a real part
   (from the manual or a catalogue), a physical constant, a material property
   with a source, or derived from those, and its comment says which. When a
   model needs a number nobody publishes (a shim stack, a piston mass), choose
   it from physics and the published behaviour it has to produce, tag it
   `[typical, confirm]`, and list it in the doc's "to confirm" section. A
   calibrated number must be a physical quantity with a sourced plausible
   range, and the bench must show it landing inside that range.
7. **Every part has a bench**: `DABIKE_BENCH(Id, "name", "summary")` in its
   .cpp prints the part's characteristic curves (the dyno sheet a real tuner
   would read) and `Check`s every number that has a published counterpart.
   The bench is the unit test; a part is not done until its bench passes and
   its doc quotes the measured numbers.
8. **Force functions are pure; the bike integrates with RK4.** The bike runs a
   fixed 960 Hz substep (16 per 60 Hz dirt step) and is integrated with
   fourth-order Runge–Kutta. Semi-implicit Euler in joint coordinates invents
   momentum and energy once bodies spin: measured on a free-falling three-link
   chain over 1 s at 960 Hz, Euler fell at 1.0056 g, gained 0.81 kg m/s of
   sideways momentum and 30 % of its energy, while RK4 held to 4e-9 kg m/s and
   5e-8 % (`bench.py --only Rider ridermb`). Spinning wheels and a crank at
   14,000 rpm make this the bike's problem too. RK4 calls every force function
   four times per substep, at trial states that are then thrown away, so:
   - a force or torque function computes from its arguments and the State it
     is given, and **changes nothing**: no heat added, no stick/slip flag
     flipped, no dirt moved inside it;
   - anything that is a degree of freedom of the bike (a crank angle, a wheel's
     spin, suspension travel) is integrated by the multibody, not kept inside a
     part: the part takes it as an argument;
   - slow state (temperatures, gas pressures, wear, a clutch's lock state) is
     advanced once per substep by `Step`, from the stage-weighted average of
     what the four force calls produced;
   - anything that leaves the bike (a stroke into the dirt, a parcel of roost)
     is emitted once per substep from those same averages, so the impulse the
     dirt receives is exactly the one the bike felt;
   - a force element between two bodies (a spring, a damper, a contact, the
     shock between frame and linkage, boot on peg) applies its equal and
     opposite forces at the **same world point** on both bodies. At two
     different points even a pure damper adds a torque that does not exist,
     and the solver's angular momentum leaks (measured: 6 kg m²/s per second
     until it was fixed). So a part's force function returns the force and the
     single point it acts at, not two points.

## Building and running the benches

```
python Tools/BikeBench/bench.py list
python Tools/BikeBench/bench.py --only Suspension fork shock
python Tools/BikeBench/bench.py all
```

`--only` builds `Common` plus the named folders, so a half-written area
elsewhere cannot break your build. The build takes a couple of seconds and is
as strict as the game build (warnings at /W4, shadowed names are errors, a
`double` to `float` conversion without a cast is an error).

Inside the game the same benches run from the console: `DaDirt.Bench <name>`.

## How the parts will meet

Nothing in one area includes another area's headers yet. Where a part needs
another's output, it takes it as an argument (the chassis's sag takes the
shock's force as a function of shock stroke; the brake takes the wheel's
radius), and its bench feeds it the reference bike's published number. The
multibody bike (BikeEngineering.md B2, B3) is where they are wired together.
