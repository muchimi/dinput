# Direct Input Listener Library - DILL

## Overview

The purpose of DILL is to provide joystick device information, including:
* device addition and removal
* device specification
* change in device state

This information is exposed via a simple C style API such that other languages, such as Python, can easily interface with it. The desired information is obtained from the DirectInput system as well as Windows' event system.

Xbox-compatible gamepads are read through Windows XInput. DILL uses the Windows
product name and adds the XInput slot number. If Windows cannot identify the
model, the name is **XInput Gamepad** followed by the slot number. When Windows
offers multiple names, the first name gets a **+** and additional names follow
on separate lines for use in tooltips. The GUID is derived from the Windows
slot, so profile bindings follow the slot if Windows
reassigns controllers.

## Diagnostic forwarding (1.8.2.0, API 2)

Call `set_log_callback(callback)` before `init()` to send native log records
to the host. The callback receives a DWORD level (0 trace, 1 debug, 2 info,
3 warning, 4 error, 5 critical), a text pointer and a byte count. Copy the
payload during the call. A dedicated worker services a bounded queue of
1,024 records. When full, the oldest record is replaced to keep input polling
responsive. Do not change lifecycle or callback registration on this worker.
Keep the callback alive until successful shutdown or startup rollback, which
drains and unregisters it. Register again before restarting.

GEX forwards messages to `system.log` with a `DILL:` prefix. Standalone
clients without a callback retain `%USERPROFILE%\Joystick Gremlin Ex\dill_debug.txt`.

## Change filtering (1.8.1.0, API 2)

Polled DirectInput, buffered DirectInput and XInput share one change filter.
Each control reports its initial sample, including neutral, then only changes.
Buttons use the pressed bit and hats use the nearest eight-way direction or
center. Fast press/release pairs are preserved. Repeated axis samples do not
restart the EMA settling timer. The filter remains active with EMA disabled.

If a device averages at least 100 callbacks per second over a five-second
window, DILL logs its name, GUID and axis/button/hat totals. Further warnings for
that device are suppressed for a minute. These counts measure data sent
toward the client, so a moving stick can also trigger a warning.

## Input muting (1.8.0.0, API 2)

DILL enumerates both interfaces. `get_default_mute(guid)` returns 1 for the
DirectInput gamepad copies previously skipped, 2 for XInput slots paired with
a separate DirectInput joystick/gamepad in a unique Windows device container,
or 0 for active devices. Ambiguous slot matches do not suppress XInput.

`set_input_mutes(rules, count)` atomically replaces all overrides. Each InputMute
holds a GUID and two DWORDs. Type 0 with index 0 mutes a device, index 1
explicitly unmutes it. Otherwise use type 1 (axis), 2 (button), or 3 (hat)
with a one-based physical index. Individual rules replace automatic muting for
that GUID. Omitted devices revert to automatic. Rules survive hotplug until
shutdown. XInput settings follow the Windows slot. Muted inputs have neutral
reads and no callbacks. Polling continues to drain buffered reports.
`is_input_muted(guid, type, index)` checks the effective filter.

## Optional axis EMA (1.7.0.0, API 2)

Call `set_axis_ema_enabled(TRUE)` to filter buffered and polled DirectInput and XInput axis callbacks. Raw callbacks remain the default for clients that do not opt in. Buttons, hats and `get_axis` reads are unchanged. Each device and axis has independent state. Disconnecting a device removes its state.

`set_axis_ema_parameters(alpha, threshold, interval_ms, settle_ms, tolerance, jump_ratio, output_delay_ms, output_delta)` updates all axes while polling. Defaults are `(0.25, 0.01, 10, 25, 1, 0.015, 1, 0.001)`. Alpha is in (0, 1]. Thresholds up to 1 are fractions of the 65535-unit range, larger values use raw units. A jump of the specified range fraction bypasses smoothing and throttling. Zero disables jump detection. The output delay and delta apply to ordinary callbacks, with delta measured on the normalized −1 to +1 scale. After quiet input the filter delivers the exact last position, using tolerance in raw units. Times are in milliseconds. Invalid arguments return FALSE without changing settings.

`reset_axis_ema()` clears history without changing parameters. The next changed sample passes immediately. In `JoystickInputData`, byte 18 uses former padding for `ema_stage` (0 raw, 1 filtered, 2 settled). Clients must check for the optional exports before reading this byte in older DLLs.
Rebind profiles that used a gamepad's previous DirectInput GUID. The two triggers
are independent axes (Z for left and Rz for right). Sticks use X/Y and Rx/Ry, and
the directional pad reports as a POV hat.

Regular HID joysticks and gamepads without XInput support use DirectInput.

## Usage

The main way of interacting with DILL occurs via the two callbacks exposed by the library.

The `set_input_event_callback` function allows setting the callback responsible to inform the the using code about the addition or removal of a device. The callback has the following form `void device_change_callback(DeviceSummary info, DeviceActionType action)`.

The `set_device_change_callback` is execute whenever a device changes its state and takes a callback of the following form `void event_callback(JoystickInputData data)`.
