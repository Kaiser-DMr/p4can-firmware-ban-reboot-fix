# SmartShift automatic shifting

Replaces the previous UI_enableSmartShift / BODY 0x334 field override.
Pedal Response and AP Accel / Regen retain their original 0x334 processing.

Source: https://github.com/kl79613/P4Can-automatic-shifting
Commit: c61c90dd40153b62271e524bcd354a75900e9749 (MIT, LICENSE retained).
The portable core, runtime adapters and local regression tests are in
`automatic_shift/`.

The service observes the three physical buses and runs on its own 10ms task.
V12 evaluates radar distances; V13/V14 uses the 0x255 + 0x12B candidate pair.
Optional independent confirmations cover D/R manual steering, Park steering and
D/R obstacle steering. Park steering sign calibration is restricted to Model Y
Legacy; choosing V12 does not implicitly calibrate another model.

On Juniper, AUTO accepts only V13/V14 vehicle advice for automatic direction
selection. A missing pair cannot fall back to V12 distances. A V12 template
alone or an ambiguous pair of templates blocks AUTO execution. Explicit V12
is unavailable on this profile. The status exposes the saved `protocol`,
`profileProtocol` and `protocolSupported`.

Requests copy fresh, validated BODY templates: V12 0x229 or V13/V14 0x678.
Preserve source brake, speed, accelerator, doors, seatbelt, template sample count,
cooldown and final confirmation gates. One physical brake press permits at most
one request. Disable/re-enable and CAN recovery retain the consumed brake epoch.
The final application TX mutex serializes execution with recovery/configuration.
Observers/templates and candidate trackers are invalidated on recovery. Passive
mode, administrative hold, unavailable controllers and unsupported BODY-A /
CHASSIS-B routing block execution. Model YL is unsupported by this port.

Settings > SmartShift exposes execution, protocol, speed bus, seatbelt and three
independent steering switches, plus the Unlock-more controls: brake-confirmation
bypass, shifts-per-brake-cycle, steering-wheel D/R/P mappings, retained wheel
brake authorization, right-wheel press-to-P, and Park radar thresholds. Status
includes candidate/source, deny reason, template readiness, request/
confirmation/failure counts, wheel state and front/rear radar rule. It is
independent of LAB.

GET /api/smartshift/stats
POST /api/smartshift/update with one or more fields:
enabled, protocol (AUTO/V12/V13V14), speedBus (0 BODY/1 CHASSIS/2 PARTY),
requireSeatbelt, requireSteering, steeringFallback, parkSteeringFallback,
brakeBypass, shiftLimit (0 = unlimited), scrollEnabled, scrollBrakeAuth,
scrollLP/scrollLN/scrollRP/scrollRN (0 none, 1 D, 2 R, 3 P, 4 D/R toggle),
pressParkMode (0 off, 1 single click, 2 hold),
maxKph (0..8), hardCutKph (1..30, >= maxKph), cooldownMs (0..10000),
pDeg/drDeg/obstacleDeg (1..720), obstacleCm (1..499),
parkSideThresholdCm (10..200, default 30), parkRearDeltaCm (50..450, default 180).

Wheel inputs are read from 0x3C2 MUX1. Right-wheel press-to-P is limited to a
zero-speed dwell and is rate-limited. Park requests can synchronize with the
physical brake lamp (BODY 0x3E2/0x3E3) and use a bounded 20 ms confirmation
burst while the request is pending. The source `gearshift/cfg_v1` namespace is
accepted once for migration; future saves use `features/autoShiftCfg`.

The two Park thresholds apply to the distance hint in `parkScans` on the status
endpoint. It reports the filtered front and rear measurements and the distance
rule. On Juniper, `parkSteeringHint` displays the source's D/R interpretation
of a fresh Park steering sample when Park steering is selected. Both hints are
diagnostic. The journal includes the observed brake lamp independently of brake
authorization.

Configuration is stored in features/autoShiftCfg with readback verification.
New normal saves use the Unlock-more-compatible 32-byte v5 record. The loader
accepts older 16, 18, 20, 22, 26 and 28-byte records and applies safe defaults
for the added controls. When an old 28-byte v4 record contains opaque extension
bytes, an edited save uses the target-only 35-byte v6 wrapper so those bytes are
retained. Existing reset operations already clear features. The old
features/smartshift word is ignored and cannot enable actual gear execution. A
new installation defaults execution OFF.

Validation: tests/test_automatic_shift_host.py compiles the three upstream core
suites and actual adapted runtime/web under ASan/UBSan, including an observed
V12 brake-triggered request and maintenance/recovery/configuration interlocks.
The standalone demo simulates configuration and status; it does not change gears.

Upstream reports testing primarily on a 2021 radar-equipped Model Y (V12).
This port has not been compiled as full firmware, flashed or tested on a vehicle.
Model 3 and Juniper execution remain unverified; host results do not prove ECU
acceptance or correct vehicle movement.
