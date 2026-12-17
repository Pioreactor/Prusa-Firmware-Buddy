# Pioreactor printer firmware

Pioreactor builds custom firmware for its production Prusa CORE One, MK4 and XL printers. We maintain a fork of Prusa-Firmware-Buddy and regularly incorporate upstream Prusa releases. The XL two- and five-tool configurations share one firmware image. [Firmware repository](https://github.com/Pioreactor/Prusa-Firmware-Buddy) · [Build instructions and bench checks](https://github.com/Pioreactor/Prusa-Firmware-Buddy/blob/master/doc/coreone-print-review.md)

## Changelog

Keep the changelog in the firmware repository and on the Vault page in sync. Add the newest entry first. For each upstream update, record the old and new Prusa tags, link the upstream release notes, and identify any Pioreactor changes carried forward, revised or retired. Include the fork commit and the models verified.

### 2026-12-17 — Keep the XL carriage by the dock during insert pauses

Cameron confirmed that XL tool docking works. M601 now leaves the empty carriage at the dock release position (Y425) and requests 180 mm of clearance within the existing Z limit. The revised position and resume motion still need a physical check.

### 2026-12-17 — More clearance for XL insert pauses

On a homed XL, M601 requests 100 mm of clearance above the higher of the current Z and highest printed layer before parking. The existing Z travel limit still applies. Physical pause and resume checks are pending.

### 2026-12-17 — Standalone MK3.5

Added `make mk3.5` on Prusa v9.2.0 with good-part review, direct MGMT reporting, printer names and cancellation reasons. Local Connect enrollment and physical verification are pending.

### 2026-12-17 — Prusa v9.2.0

Merged [Prusa v9.2.0](https://github.com/prusa3d/Prusa-Firmware-Buddy/releases/tag/v9.2.0) over v8.0.3 in Pioreactor commit `d03211bf2`. Physical checks are pending for CORE One, MK4 and both XL tool configurations.

- Retained good-part review, MGMT receipts and run reports, printer names, stop reasons and knob focus, per-object reasons from the printer and Connect, and XL M601 tool docking and recovery.
- Selected stock Wi-Fi and peripheral firmware by upstream version and model. CORE One now uses the release ANFC and xBuddy extension images alongside the custom mainboard firmware.

### 2026-12-16 — Dock the XL tool during M601 insert pauses

**Upstream base** Prusa v8.0.3. 8.0.3-PILOT+17116. Physical verification pending.

- On a homed XL with the toolchanger enabled, M601 docks the active tool and returns the empty carriage to the rear pause position. Resume picks up the same physical tool before reheating. Touchscreen pauses, Connect pauses and M600 retain their existing behaviour.

### 2026-12-16 — Restore knob control after stopping a print

**Upstream base** Prusa v8.0.3. 8.0.3-PILOT+17115. Physical verification pending for CORE One, MK4 and XL.


- Restore knob focus to Home after choosing a stop reason or Skip.

### 8.0.3-PILOT+17113

- Show the configured hostname in the header when space permits. Convert lowercase letters to uppercase and hyphens to underscores so `xl-03` appears as `XL_03`.
- Report finished and aborted file prints to MGMT's `print_runs` table separately from inventory receipts. Include the final number of distinct cancelled objects, planned count when reliable, elapsed seconds, reported progress and estimated extruded millimetres.
- After a stop, select the cause or Skip. Both send a run report. Aborted jobs never create an inventory receipt. Reporting remains best effort.

### 2026-12-09 — Good-part counts on the finished screen

**Upstream base:** [Prusa v8.0.3](https://github.com/prusa3d/Prusa-Firmware-Buddy/releases/tag/v8.0.3). **Pioreactor commit:** [ce871c3ba](https://github.com/Pioreactor/Prusa-Firmware-Buddy/commit/ce871c3baa20420e9d67faa1466a2e0a87e8eb49). Confirmed on physical CORE One, MK4 and XL printers.

- After a completed file print, the operator inspects the plate, turns the knob to adjust the good-part count, and presses to save. Zero is valid. Holding the knob skips the review.
- A filename such as `fan-riser_qty50_mgmt-798.bgcode` identifies the MGMT item and plate quantity. On a 50-part plate with two canceled objects, the screen suggests 48 and allows up to 50. An unknown or conflicting quantity starts manual entry at zero.
- Confirmation sends the result directly to MGMT’s build-receipts endpoint, with up to two retries after a transient failure. The printer serial and firmware job ID let MGMT deduplicate retries and distinguish reprints of the same file. Delivery is best-effort and pending results do not survive a reboot.
- The XL layout leaves room for five material rows and the prime tower beneath the count.
