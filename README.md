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
