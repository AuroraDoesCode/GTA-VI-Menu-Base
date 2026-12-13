#pragma once
#include "core/native_context.hpp"
#include <Windows.h>
#include <cstdint>
#include <cstring>

namespace aurora::native::vehicle_tracker_readback {
inline constexpr std::uint32_t image_timestamp = 1794606036u;
inline constexpr std::uint32_t image_size = 0x0B06D000u;
inline constexpr std::uintptr_t entity_resolve_rva = 0x007BA630;
inline constexpr std::uintptr_t vehicle_resolve_rva = 0x00D35050;
inline constexpr std::uintptr_t mod_component_rva = 0x04E681D0;
inline constexpr std::uintptr_t mod_component_ecs_rva = 0x04E68150;
inline constexpr std::uintptr_t part_get_rva = 0x01244DC0;
inline constexpr std::uint32_t tracker_slot_hash = 0x8C570222u;

class Reader {
    using Resolve = std::uint64_t(__fastcall*)(const void*);
    using Component = std::uint64_t(__fastcall*)(std::uint32_t);
    using PartGet = void(__fastcall*)(std::uint32_t*, std::uint32_t, std::uint32_t);
    std::uintptr_t base_ = 0;
    bool valid_ = false;
    bool vehicle_resolver_valid_ = false;

    bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept {
        SIZE_T copied = 0;
        return address >= 0x10000 && size && address <= UINTPTR_MAX - size &&
               ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), out, size, &copied) && copied == size;
    }
    template <class T> bool read(std::uintptr_t address, T& value) const noexcept {
        return read(address, &value, sizeof(value));
    }
    bool executable(std::uintptr_t rva) const noexcept {
        MEMORY_BASIC_INFORMATION info{};
        const auto address = base_ + rva;
        if (!base_ || !VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) ||
            info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto protection = info.Protect & 0xff;
        return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ ||
               protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
    }
    std::uint64_t resolve(std::uintptr_t rva, const Guid& guid) const noexcept {
        __try {
            return reinterpret_cast<Resolve>(base_ + rva)(&guid);
        } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    std::uint64_t component(std::uintptr_t rva, std::uint32_t ecs) const noexcept {
        __try {
            return reinterpret_cast<Component>(base_ + rva)(ecs);
        } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    bool get_part(std::uint32_t ecs, std::uint32_t* item) const noexcept {
        *item = 0;
        __try {
            reinterpret_cast<PartGet>(base_ + part_get_rva)(item, ecs, tracker_slot_hash);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) { *item = 0; return false; }
    }

  public:
    bool configure(std::uintptr_t base, std::uint32_t timestamp, std::uint32_t size) noexcept {
        valid_ = false;
        vehicle_resolver_valid_ = false;
        base_ = 0;
        if (!base || timestamp != image_timestamp || size != image_size) return false;
        base_ = base;
        vehicle_resolver_valid_ = executable(vehicle_resolve_rva);
        valid_ = executable(entity_resolve_rva) && vehicle_resolver_valid_ &&
                 executable(mod_component_rva) && executable(mod_component_ecs_rva) && executable(part_get_rva);
        if (!vehicle_resolver_valid_) base_ = 0;
        return valid_;
    }
    bool available() const noexcept { return valid_; }
    bool vehicle_resolver_available() const noexcept { return vehicle_resolver_valid_; }
    bool resolve_vehicle_address(const Guid& guid, std::uintptr_t& address) const noexcept {
        address = 0;
        if (!vehicle_resolver_valid_) return false;
        const auto vehicle = resolve(vehicle_resolve_rva, guid);
        if (vehicle < 0x10000 || vehicle > UINTPTR_MAX - 0xA0) return false;
        std::uint32_t ecs = 0;
        if (!read(static_cast<std::uintptr_t>(vehicle + 0x9C), ecs) || !ecs) return false;
        address = static_cast<std::uintptr_t>(vehicle);
        return true;
    }
    bool read_tracker(const Guid& guid, std::uint32_t& item) const noexcept {
        item = 0;
        if (!valid_) return false;
        const auto entity = resolve(entity_resolve_rva, guid);
        std::uintptr_t vehicle = 0;
        const bool has_vehicle = resolve_vehicle_address(guid, vehicle);
        const auto target = has_vehicle ? static_cast<std::uint64_t>(vehicle) : entity;
        std::uint32_t ecs = 0;
        if (!target || !read(static_cast<std::uintptr_t>(target + 0x9C), ecs) || !ecs) return false;
        const auto comp = component(mod_component_rva, ecs);
        if (!comp) return false;
        if (!get_part(ecs, &item)) return false;
        if (item == tracker_slot_hash) item = 0;
        return true;
    }
};
}
