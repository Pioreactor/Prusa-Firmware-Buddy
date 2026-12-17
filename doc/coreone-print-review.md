# CORE One, MK4, MK3.5 and XL print review pilot

The firmware base is [Prusa v9.2.0](https://github.com/prusa3d/Prusa-Firmware-Buddy/releases/tag/v9.2.0), commit `cf37f497cc034886fbd0d87f95111f624ae99c1c`. Physical verification of this version is pending.

On 2026-12-09, Cameron confirmed the print-count pilot worked on physical CORE One, MK4 and XL printers. The XL two- and five-tool configurations share one firmware image.

## Build

On this prepared Apple Silicon checkout, run `make coreone mk4 xl` for the Local Connect models and `make mk3.5` for the standalone MK3.5. Each unsigned image includes its bootloader and is written to `build/pilot/<model>_release_boot/firmware.bbf`. Run `make test-review` for the review and JSON host tests. Run `make test-connect` for the Connect, planner and registration host tests.

On a host supported by the upstream bootstrap, use `python utils/build.py --preset coreone --build-type release --bootloader yes`. For this Mac, the Makefile uses Python 3.12 in `.venv`, the upstream requirements, upstream Ninja and CMake dependencies, and Arm GNU Toolchain 13.3.Rel1 extracted under `scratch/arm-gnu-toolchain-13.3.rel1-darwin-arm64-arm-none-eabi`. The upstream bootstrap supplied the CORE One bootloader and MMU image. Its ESP8266 SDK does not support Darwin arm64.

Use the matching stock BBFs from the linked Prusa release. Verify each SHA-256 before unpacking. The Makefile reads the upstream version from `version.txt` and uses a separate directory for each model.

| Model | Official file | SHA-256 |
| --- | --- | --- |
| coreone | `COREONE_COREONE+GEN2_firmware_9.2.0.bbf` | `27643c619252b48e5199718afd7074a9781561570f48e2076137dea6d9f31238` |
| mk4 | `MK4_MK4S_MK3.9_MK3.9S_firmware_9.2.0.bbf` | `7e37c870c63974814dc984903360b04adc69b4868cff4f4ed50dcb5d01751341` |
| mk3.5 | `MK3.5_MK3.5S_firmware_9.2.0.bbf` | `6343d5083e1205f38e98145056c31be67f0606be4e07d30ce770eea3f3c18654` |
| xl | `XL_XL+_firmware_9.2.0.bbf` | `0e219a3eb42cadb206ce9edab827720031a6d2945c947a0a6decda0c0deb7ad4` |

In each empty `scratch/v9.2.0/<model>/` directory, run `../../../.venv/bin/python ../../../utils/unpack_bbf.py --input-file /path/to/stock.bbf`. Copy the files from `resources.tar` under `/esp/` and, where present, `/puppies/` into that same directory by basename. All four targets use the release Wi-Fi images. CORE One also uses the stock ANFC and xBuddy extension images, and XL uses the stock Dwarf, modular bed, CAN, tool offset sensor and heater controller images.

## Standalone MK3.5

Run `make mk3.5`. Use `build/pilot/mk3.5_release_boot/firmware.bbf` for the MK3.5. Its BBF identifies the printer by type 1, version 3 and subversion 5. The MK4 shares type 1 but uses version 4.

The MK3.5 is outside the Local Connect publishing workflow. Use a USB file for the bench checks below and cancel objects from Tune. The review runs on the printer. Receipts and run reports go directly to MGMT when the printer can reach `mgmt.local`. Defer remote cancellation checks until enrollment.

## Original MK4

For single-material plates on the original MK4, run `make mk4` from the same checkout. The upstream MK4 release preset selects the xBuddy board and the MK4 bootloader. The unsigned image is `build/pilot/mk4_release_boot/firmware.bbf`. Use the same filename convention and bench checks below for both printers.

## XL with two or five toolheads

Run `make xl` on this checkout. Both printers use `build/pilot/xl_release_boot/firmware.bbf`. The XL mainboard counts enabled tools at runtime. Counts are per printed object on a one-SKU plate, including when several tools contribute to the same object.

On each XL, use the physical acceptance checks below. On the two-tool machine, use both tools on the same SKU. On the five-tool machine, check that all five material rows and the prime-tower row fit below the count when the slicer reports them. Confirm that each receipt appears under the corresponding XL's serial number in MGMT.

Check that an M601 insert pause docks the active tool on a homed multi-tool XL, leaves the empty carriage at the dock release position (Y425) with up to 180 mm of bed clearance, and picks up the same tool on resume before reheating. Confirm that a normal touchscreen or Connect pause leaves the tool attached.

## Collection on the bench

Name the plate file `<description>_mgmt-<inventory item ID>.bgcode` (or `.gcode`), for example `fan-riser_qty50_mgmt-798.bgcode` for Fan riser, MGMT item 798. The optional `_qty50` token supplies the planned quantity when the file has no explicit `M486 T` total. The suggestion subtracts the distinct objects marked canceled at completion. The knob allows zero through the full planned plate quantity, including canceled objects. With missing or conflicting totals, the knob starts at zero. On confirmation the printer POSTs the result to `http://mgmt.local/api/v1/inventory/<item_id>/build-receipts`. A filename without the ID suffix is skipped. Point bench name resolution at development MGMT.

MGMT retains the run in `print_results` and receives the good parts into the item's stocked bin. BOM inputs are consumed for the planned attempts, or for the confirmed count when the plan is unknown. An unknown plan with zero good parts records the run only. Refresh the item's inventory page to see its on-hand count. The printer serial and firmware job ID identify the run. A timeout, HTTP 408, 429 or 5xx triggers up to two further attempts, after one and two seconds. The send runs in the background. A reboot, an exhausted retry budget or a second confirmation while a send is still active can lose the result. MGMT treats duplicate deliveries as the same receipt. The printer keeps no delivery history.

## Printer names and run logging

Set the network hostname to the lowercase, hyphenated Local Connect name. For example, `coreone-01` displays and logs as `COREONE_01`. The header reserves room for the screen title and hides the name if space runs out. Changing the hostname temporarily reconnects networking. Verify the final hostname in Local Connect before retrying a command that lost its connection.

On reaching the finished or stopped screen, file prints (including untagged files) report to `POST http://mgmt.local/api/v1/print-runs`. For an abort, choose a reason or Skip to send the report. A stop during preview is excluded. This report has no effect on stock. The existing good-count review and build receipt remain separate. Both deliveries are best effort, with no persistent retry queue. Loss of power before the screen appears, leaving the reason unanswered or a busy sender can leave a gap.

The cancelled count is the number of distinct object IDs still cancelled at the end. Resumed objects do not count. Aborting a plate does not mark every object cancelled. Filament is an estimate from the change in the printer's all-tool extrusion odometer, in mm. An unavailable estimate is sent as -1 and stored as NULL. The progress value is the last printer-reported percentage. Printer serial and 16-bit job ID identify a run, so counter resets and wraparound can cause conflicts.

To compare cancellations with independently confirmed quantities in MGMT:

```sql
SELECT r.printer_name, r.filename, r.outcome, r.reason, r.planned, r.cancelled,
       p.good_count, r.elapsed_s, r.progress, r.filament_mm, r.received_at
FROM print_runs r LEFT JOIN print_results p USING (printer, job_id)
ORDER BY r.received_at DESC LIMIT 50;
```

## Physical acceptance test

Use a one-SKU test file with six objects and an explicit `M486 T6`. After each ordinary completion, unload and inspect the plate before pressing the knob.

| Run | Operator action | Expected on the development inventory page |
| --- | --- | --- |
| Full count | Press the knob once with **6** displayed. | On-hand increases by 6. |
| Adjust | Reprint the same file. Cancel one object during the print. At completion expect **5**, turn one step counterclockwise to **4**, then press. | On-hand increases by 4. Material is consumed for 6 attempts. |
| Filename quantity | Reprint a six-object file named `cap_qty6_mgmt-<item ID>.bgcode` with object labels but no `M486 T`. Cancel two objects. | Pressing at **4** records good 4, planned 6. |
| Zero | Reprint, turn down to **0** and press. | On-hand stays the same. Material is consumed for the planned attempts. |
| Dismiss | Reprint, adjust the count, then hold and release the knob and choose **Done**. | No row for the dismissed run. Earlier results survive. |
| Missing metadata | Print a file without an explicit total or quantity token, using the same item-ID suffix. | The screen starts at **0**. Turn up to the inspected count and press. On-hand increases by the confirmed count. |
| Abort | Cancel two objects, resume one, then stop the file and choose Bed adhesion. | One aborted run with cancelled=1 and the reason. No inventory receipt or stock change. |
| Knob after abort | Stop a file and choose Layer shift. Turn left, turn right, then press the knob. | Home starts selected. Focus moves to Reprint and back to Home. Pressing exits to Home. |
| Skip reason | Stop another print and select Skip. | One aborted run with a NULL reason. Press the knob to return Home. |
| Skip count | Finish a six-part plate with two cancellations and dismiss the review. | One finished run with cancelled=2 and no receipt. |

Check that the summary text fits, knob focus is visible, Done and Reprint remain reachable, and the reported serial, filename, job ID and UTC end time agree with the pilot. The unsigned image requires a printer configured to accept custom firmware. [Prusa custom firmware guidance](https://help.prusa3d.com/article/flashing-custom-firmware-core-one-l-core-one-mk4-s-mk3-9-s-mk3-5-s_814967)

### Per-object cancellation reasons (PILOT+17117)

Install MGMT migration 052 before rollout. On the printer, cancel an object from
Tune. Cancellation takes effect before the optional menu opens. Local Connect
office.2 offers the same choices in its confirmation dialog and sends an optional
numeric `reason` in the `CANCEL_OBJECT` kwargs. Remote actions do not open a
second prompt on the printer.

The run report includes `object_reasons`, a string indexed by zero-based M486
object ID. Trailing dashes can be omitted. A dash denotes an active object.
Codes 0–7 mean Skip, Bed adhesion, Spaghetti, Filament issue, Layer shift,
Wrong file or material, Machine fault and Other. For example, `-2--0` means
object 1 was spaghetti and object 4 had no reason. MGMT stores those two rows
in `print_run_cancellations` keyed by printer, job_id and object_id. The
whole-run reason is independent. Only final cancellations count. Restoring
a part clears its reason. A power cycle can lose reasons held in RAM.

Bench check on a disposable plate with at least four objects. Cancel one locally,
one remotely, skip a third, and restore one. Finish the print and check the
remaining IDs and reasons against the run count. Repeat with an aborted run
and a different stop reason. Verify the next run starts with no cancellations.
