// Copyright (C) 2026 EMCS (Gremlin Ex (GEX) contributions)
//
// Written for Gremlin Ex by Muchimi
// Some portions are derived from the original 2019 Joystick Gremlin by Lionel Ott and other contributors.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.



#pragma once

#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800

#include <windows.h>
#include <Dbt.h>
#include <dinput.h>

#include <mutex>
#include <array>
#include <cstddef>
#include <vector>
#include <cstdint>
#include <string>
#include <stdexcept>
#include <unordered_map>


namespace std
{
    template<> struct hash<GUID>
    {
        /** 
         * \brief Hash computation for GUID instances.
         *
         * This has is intended for use with std::unordered_map and as such
         * is not required to maintain the uniqueness of the GUID.
         *
         * \param guid GUID instance to compute the hash of
         * \return hash value for the provided GUID instance
         */
        std::size_t operator()(GUID const& guid) const
        {
            return std::hash<DWORD>()(
                guid.Data1 ^
                ((guid.Data2 << 16) | guid.Data3) ^
                *(DWORD*)(guid.Data4) ^
                *(DWORD*)(guid.Data4 + 4)
            );
        }
    };
}

/**
 * \brief Physical input types available on joysticks.
 */
enum class JoystickInputType : UINT8
{
    Axis = 1,
    Button = 2,
    Hat = 3
};

/**
 * \brief Device state change types.
 */
enum class DeviceActionType : UINT8
{
    Connected = 1,
    Disconnected = 2
};

/**
 * \brief Joystick input event data.
 *
 * Stores information about a single joystick input event.
 */
struct JoystickInputData
{
    GUID                                device_guid;
    JoystickInputType                   input_type;
    // In case of an axis this is the axis_index and not the linear_index
    UINT8                               input_index;
    // Former ABI 2 padding. 0 = raw, 1 = EMA, 2 = exact settled position.
    UINT8                               ema_stage;
    LONG                                value;
};
static_assert(sizeof(JoystickInputData) == 24 && offsetof(JoystickInputData, value) == 20, "DILL input ABI");

struct InputMute
{
    GUID device_guid;
    DWORD type;  // 0 = whole device, otherwise JoystickInputType
    DWORD index; // type 0: 0 mute, 1 unmute. Otherwise one-based physical ID
};
static_assert(sizeof(InputMute) == 24, "DILL mute ABI");

/**
 * \brief Stores axis information.
 *
 * Stores the linear and axis index of a single axis.
 */
struct AxisMap
{
    DWORD                               linear_index;
    DWORD                               axis_index;
};

/**
 * \brief Holds information about the configuration of a single
 *        joystick device.
 *
 * All data required to handle future data from the particular
 * joystick device.
 */
struct DeviceSummary
{
    GUID                                device_guid;
    DWORD                               vendor_id;
    DWORD                               product_id;
    DWORD                               joystick_id;
    char                                name[MAX_PATH];
    DWORD                               axis_count;
    DWORD                               button_count;
    DWORD                               hat_count;
    AxisMap                             axis_map[8];
    WORD                                usage_page;
    WORD                                usage;
};

/**
 * \brief Filter history belongs to one physical axis and expires on disconnect.
 */
struct AxisEmaState
{
    bool initialized = false;
    bool pending = false;
    double smoothed = 0, last_sent = 0, last_input_ms = 0, last_process_ms = 0, last_output_ms = 0;
    LONG raw = 0, output = 0;
};

struct DeviceState
{
    DeviceState();

    struct SeenInputs
    {
        bool snapshot = false;
        std::array<bool, 9> axes{};
        std::array<bool, 129> buttons{};
        std::array<bool, 5> hats{};
    } seen;
    std::array<BYTE, offsetof(DIJOYSTATE2, lVX)> snapshot{};

    struct CallbackRate
    {
        ULONGLONG start = 0, next_log = 0;
        DWORD axes = 0, buttons = 0, hats = 0;
    } rate;

    std::vector<LONG>                   axis;
    std::array<AxisEmaState, 9>         ema{};
    std::vector<bool>                   button;
    std::vector<LONG>                   hat;
};

/**
 * \brief Holds information about devices and their state.
 */
struct DeviceDataStore
{
    //! Maps from GUID to DirectInput device instance
    std::unordered_map<GUID, LPDIRECTINPUTDEVICE8> device_map;
    //! Indicates whether or not a device is buffered
    std::unordered_map<GUID, bool> is_buffered;
    //! Caches DeviceSummary for devices
    std::unordered_map<GUID, DeviceSummary> cache;
    //! Last known state of the device
    std::unordered_map<GUID, DeviceState> state;
    //! Flag indicating whether or not the device is fully operational
    std::unordered_map<GUID, bool> is_ready;
    //! List of active GUIDs
    std::vector<GUID> active_guids;
};


//! Callback for joystick value change events
typedef void (*JoystickInputEventCallback)(JoystickInputData);
//! Level 0..5 = trace/debug/info/warning/error/critical. Text is valid only during the call.
typedef void (*DiagnosticCallback)(DWORD level, const char* text, size_t length);
//! Callback for device change events
typedef void (*DeviceChangeCallback)(DeviceSummary, DeviceActionType);


/**
 * \brief Returns the string representation of the provided GUID.
 *
 * \param guid GUID instance to convert to string
 * \return string representation of the provided GUID instance
 */
__declspec(dllexport)
std::string guid_to_string(GUID guid);

/**
 * \brief Returns the string representation of a given error id.
 *
 * \param message_id error message id to translate
 * \return textual representation of the provided error code
 */
std::string error_to_string(DWORD message_id);

/**
 * \brief Callback for window creation.
 *
 * Subscribes toe device change events.
 */
BOOL on_create_window(HWND window_hdl, LPARAM l_param);

/**
 * \brief Callback for device change notifications.
 *
 * Handles processing device change notifications if they relate to joystick
 * like devices.
 */
BOOL on_device_change(LPARAM l_param, WPARAM w_param);

/**
 * \brief Handles messages from Windows' messaging system.
 */
LRESULT CALLBACK window_proc(
    HWND                                window_hdl,
    UINT                                msg_type,
    WPARAM                              w_param,
    LPARAM                              l_param
);

/**
 * \brief Aggregates the data about a single DirectInput message event.
 *
 * \param data message content holding information about the event
 * \param guid identifier of the device who caused the event
 */
void emit_joystick_input_event(
    DIDEVICEOBJECTDATA const&           data,
    GUID const&                         guid
);

/**
 * \brief Aggregates the data about a single DirectInput device.
 *
 * \param instance device instance holding the information
 * \param guid identifier of the device being updated
 */
void process_buffered_events(LPDIRECTINPUTDEVICE8 instance, GUID const& guid);

/**
 * \brief Thread function handling joystick messages.
 */
DWORD WINAPI joystick_update_thread(LPVOID l_param);

/**
 * \brief Handles general windows messages.
 */
DWORD WINAPI message_handler_thread(LPVOID l_param);

/**
 * \brief Creates the "window" infrastructure needed to receive messages.
 */
HWND create_window();

/**
 * \brief Callback processing a single DirectInput device.
 */
BOOL CALLBACK handle_device_cb(LPCDIDEVICEINSTANCE instance, LPVOID data);

/**
 * \brief Fill struct with things
 */
BOOL CALLBACK set_axis_range(LPCDIDEVICEOBJECTINSTANCE lpddoi, LPVOID pvRef);

/**
 * \brief Enumerates all DirectInput devices present on the system.
 */
void enumerate_devices();

/**
 * \brief Performs device initialization.
 *
 * \param guid GUID of the device to initialize
 * \param name name of the device being initialized
 */
void initialize_device(GUID guid, std::string name, WORD usage_page = 0, WORD usage = 0);

/**
 * \brief Returns the indices of axes used by the device.
 *
 * \param guid GUID of the device to return axes indices for
 * \return list of used axes indices
 */
std::vector<int> used_axis_indices(GUID guid);

/**
 * \brief Returns the vendor id of the HID device.
 *
 * \param device pointer to the device
 * \param guid GUID of the device
 * \return vendor usb id
 */
DWORD get_vendor_id(LPDIRECTINPUTDEVICE8 device, GUID guid);

/**
 * \brief Returns the product id of the HID device.
 *
 * \param device pointer to the device
 * \param guid GUID of the device
 * \return product usb id
 */
DWORD get_product_id(LPDIRECTINPUTDEVICE8 device, GUID guid);

/**
 * \brief Returns the joystick id assigned by windows to the device.
 *
 * \param device pointer to the device
 * \param guid GUID of the device
 * \return windows joystick id
 */
DWORD get_joystick_id(LPDIRECTINPUTDEVICE8 device, GUID guid);


// Versioned, fixed-width ABI description, filled only when size matches.
struct DillAbiInfo
{
    DWORD api_version;
    DWORD struct_size;
    DWORD guid_size;
    DWORD device_summary_size;
    DWORD input_data_size;
    DWORD axis_map_size;
    DWORD usage_page_offset;
    DWORD usage_offset;
    DWORD input_type_offset;
    DWORD input_index_offset;
    DWORD input_value_offset;
};

extern "C"
{
    // Idempotent owner-thread shutdown. Joins callbacks before returning TRUE.
    // A call from a native callback requests stop and returns FALSE/ERROR_BUSY;
    // the owner must call shutdown again to join and release handles.
    __declspec(dllexport) BOOL shutdown();
    __declspec(dllexport) DWORD get_api_version();
    __declspec(dllexport) BOOL is_initialized();
    __declspec(dllexport) BOOL is_worker_thread();
    __declspec(dllexport) BOOL get_abi_info(DillAbiInfo* info, size_t size);
    // Errors belong to the calling thread; initialization failures are forwarded from the worker.
    __declspec(dllexport) LONG get_last_error_code();
    __declspec(dllexport) size_t get_last_error_message(char* buffer, size_t capacity);
    // If capacity is too small, count reports the required size and buffer is untouched.
    __declspec(dllexport) BOOL get_device_snapshot(DeviceSummary* buffer, size_t capacity, size_t* count, std::uint64_t* generation);
    // Last initialization/poll HRESULT for this GUID; ERROR_NOT_FOUND when unknown.
    __declspec(dllexport) LONG get_device_error(GUID guid);

    /**
     * \brief Initializes the library.
     */
    __declspec(dllexport)
    BOOL init();

    /**
     * \brief Sets the callback for input events.
     *
     * \param cb callback to use from now on
     */
    __declspec(dllexport)
    void set_input_event_callback(JoystickInputEventCallback cb);

    // Install before init. Successful shutdown and failed init drain and detach it.
    __declspec(dllexport) BOOL set_log_callback(DiagnosticCallback cb);

    // Optional API 2 extension. Disabled until requested by the client.
    __declspec(dllexport) BOOL set_axis_ema_enabled(BOOL enabled);
    __declspec(dllexport) BOOL set_axis_ema_parameters(double alpha, double threshold,
        double interval_ms, double settle_ms, double tolerance, double jump_ratio,
        double output_delay_ms, double output_delta);
    __declspec(dllexport) void reset_axis_ema();
    // 0 active, 1 legacy hidden DirectInput gamepad, 2 paired XInput slot.
    __declspec(dllexport) DWORD get_default_mute(GUID guid);
    __declspec(dllexport) BOOL is_input_muted(GUID guid, DWORD type, DWORD index);
    // Atomically replace all mutes, including rules for unplugged devices.
    __declspec(dllexport) BOOL set_input_mutes(const InputMute* rules, size_t count);

    /**
     * \brief Sets the callback for device change events.
     *
     * \param cb callback to use from now on
     */
    __declspec(dllexport)
    void set_device_change_callback(DeviceChangeCallback cb);

    /**
     * \brief Returns the DeviceSummary for the device with the provided index.
     *
     * \param index index of the device to return
     * \param DeviceSummary of the device with the provided index
     */
    __declspec(dllexport)
    DeviceSummary get_device_information_by_index(size_t index);

    __declspec(dllexport)
    DeviceSummary get_device_information_by_guid(GUID guid);

    /**
     * \brief Returns the number of available devices.
     *
     * \return number of available devices
     */
    __declspec(dllexport)
    size_t get_device_count();

    __declspec(dllexport)
    bool device_exists(GUID guid);

    /**
     * \brief Returns the current axis value.
     *
     * The provided index is an "axis_index", i.e. not a linear one but the
     * index specifying a particular axis with gaps.
     *
     * \param guid GUID of the device to query
     * \param index axis index to query
     * \return current axis value of the provided device and axis
     */
    __declspec(dllexport)
    LONG get_axis(GUID guid, DWORD index);

    /**
     * \brief Returns the state of a button on a given device.
     *
     * \param guid GUID of the device to query
     * \param index the index of the button to query
     * \return current state of the queried button
     */
    __declspec(dllexport)
    bool get_button(GUID guid, DWORD index);

    /**
     * \brief Returns the state of a hat on a given device.
     *
     * \param guid GUID of the device to query
     * \param index the index of the hat to query
     * \return current state of the queried hat
     */
    __declspec(dllexport)
    LONG get_hat(GUID guid, DWORD index);
}
