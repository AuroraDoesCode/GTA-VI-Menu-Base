#pragma once
#include "core/native_context.hpp"
#include <Windows.h>
#include <array>
#include <cstdint>
#include <limits>

namespace aurora::native::vehicle_neon {
inline constexpr std::uint32_t image_timestamp = 1794606036u;
inline constexpr std::uint32_t image_size = 0x0B06D000u;
inline constexpr std::uintptr_t get_script_handle_rva = 0x002A6520;
inline constexpr std::uintptr_t get_engine_component_rva = 0x04DB7A10;
inline constexpr std::uintptr_t get_shader_effect_rva = 0x04F56F90;
inline constexpr std::uintptr_t set_neon_channels_rva = 0x04A9E430;
inline constexpr std::uintptr_t set_primary_rgb_rva = 0x04AA19C0;

struct alignas(16) ScriptHandle {
    std::uint64_t low = 0;
    std::uint64_t high = 0;
    bool valid() const noexcept { return low != 0 || high != 0; }
};

class Controller {
    std::uintptr_t base_ = 0;
    bool channels_ready_ = false;
    bool colour_ready_ = false;

    bool executable(std::uintptr_t rva) const noexcept {
        if (!base_ || !rva || rva >= image_size || sizeof(void*) > image_size - rva ||
            base_ > std::numeric_limits<std::uintptr_t>::max() - rva) return false;
        MEMORY_BASIC_INFORMATION info{};
        const auto address = base_ + rva;
        if (!VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) ||
            info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto protection = info.Protect & 0xff;
        return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ ||
               protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
    }
    bool read(std::uintptr_t address, void* output, std::size_t size) const noexcept {
        if (address < 0x10000 || !output || !size || address > UINTPTR_MAX - size) return false;
        SIZE_T copied = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                                 output, size, &copied) && copied == size;
    }
    template <class T> bool read(std::uintptr_t address, T& value) const noexcept {
        return read(address, &value, sizeof(value));
    }
    bool road_vehicle(std::uintptr_t vehicle) const noexcept {
        if (vehicle < 0x10000 || vehicle > UINTPTR_MAX - 0x200) return false;
        std::uintptr_t model_info = 0;
        std::uint8_t vehicle_type = 0, vehicle_class = 0xff;
        if (!read(vehicle + 0x20, model_info) || model_info < 0x10000 ||
            model_info > UINTPTR_MAX - 0x1DD || !read(model_info + 0x1DC, vehicle_type) ||
            !read(vehicle + 0xFA, vehicle_class)) return false;
        return (vehicle_type == 0 || vehicle_type == 2 || vehicle_type == 7) && vehicle_class <= 6;
    }
    bool engine_component(std::uintptr_t vehicle) const noexcept {
        if (!executable(get_engine_component_rva)) return false;
        std::uint32_t entity_id = 0;
        if (!read(vehicle + 0x9C, entity_id) || !entity_id) return false;
        std::uintptr_t component = 0;
        __try {
            using Fn = std::uintptr_t(__fastcall*)(std::uint32_t);
            component = reinterpret_cast<Fn>(base_ + get_engine_component_rva)(entity_id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return component > 0x10000;
    }
    bool shader_effect(std::uintptr_t vehicle) const noexcept {
        if (!executable(get_shader_effect_rva)) return false;
        std::uintptr_t draw_handler = 0;
        if (!read(vehicle + 0x28, draw_handler) || draw_handler < 0x10000) return false;
        std::uintptr_t effect = 0;
        __try {
            using Fn = std::uintptr_t(__fastcall*)(std::uintptr_t);
            effect = reinterpret_cast<Fn>(base_ + get_shader_effect_rva)(draw_handler);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return effect > 0x10000;
    }
    bool script_handle(std::uintptr_t vehicle, ScriptHandle& handle) const noexcept {
        handle = {};
        if (!executable(get_script_handle_rva)) return false;
        __try {
            using Fn = void(__fastcall*)(std::uintptr_t, ScriptHandle*, std::uint32_t);
            reinterpret_cast<Fn>(base_ + get_script_handle_rva)(vehicle, &handle, 2);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            handle = {};
            return false;
        }
        return handle.valid();
    }

  public:
    bool configure(std::uintptr_t base, std::uint32_t timestamp, std::uint32_t size) noexcept {
        base_ = 0;
        channels_ready_ = false;
        colour_ready_ = false;
        if (!base || timestamp != image_timestamp || size != image_size) return false;
        base_ = base;
        channels_ready_ = executable(get_script_handle_rva) &&
                          executable(get_engine_component_rva) &&
                          executable(set_neon_channels_rva);
        colour_ready_ = executable(get_script_handle_rva) &&
                        executable(get_shader_effect_rva) &&
                        executable(set_primary_rgb_rva);
        return channels_ready_ || colour_ready_;
    }
    bool channels_available() const noexcept { return channels_ready_; }
    bool colour_available() const noexcept { return colour_ready_; }
    bool set_channels(std::uintptr_t vehicle, const std::array<bool, 4>& channels) const noexcept {
        if (!channels_ready_ || !road_vehicle(vehicle) || !engine_component(vehicle)) return false;
        ScriptHandle handle{};
        if (!script_handle(vehicle, handle)) return false;
        __try {
            using Fn = void(__fastcall*)(const ScriptHandle*, std::uint8_t, std::uint8_t,
                                         std::uint8_t, std::uint8_t);
            reinterpret_cast<Fn>(base_ + set_neon_channels_rva)(
                &handle, static_cast<std::uint8_t>(channels[0]),
                static_cast<std::uint8_t>(channels[1]), static_cast<std::uint8_t>(channels[2]),
                static_cast<std::uint8_t>(channels[3]));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return true;
    }
    bool set_colour(std::uintptr_t vehicle, std::uint8_t red, std::uint8_t green,
                    std::uint8_t blue) const noexcept {
        if (!colour_ready_ || !road_vehicle(vehicle) || !shader_effect(vehicle)) return false;
        ScriptHandle handle{};
        if (!script_handle(vehicle, handle)) return false;
        __try {
            using Fn = void(__fastcall*)(const ScriptHandle*, std::uint32_t,
                                         std::uint32_t, std::uint32_t);
            reinterpret_cast<Fn>(base_ + set_primary_rgb_rva)(
                &handle, static_cast<std::uint32_t>(red),
                static_cast<std::uint32_t>(green), static_cast<std::uint32_t>(blue));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return true;
    }
};
}
