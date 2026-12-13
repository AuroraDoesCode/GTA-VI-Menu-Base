#include "games/gta_v_enhanced/script_patches.hpp"
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

using namespace aurora::enhanced::script;

void check_at(bool value, int line) {
    if (!value) { std::fprintf(stderr, "failed at %d\n", line); std::abort(); }
}
#define check(value) check_at((value), __LINE__)

struct TestProgram {
    std::uint32_t hash{0x12345678};
    std::uint32_t size{0x4020};
    std::vector<std::unique_ptr<std::uint8_t[]>> pages;
    std::vector<std::uint8_t*> page_ptrs;
    std::uint8_t** blocks{};

    TestProgram() {
        const auto count = (size + 0x3fff) / 0x4000;
        pages.resize(count);
        page_ptrs.resize(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto bytes = i + 1 == count ? size - static_cast<std::uint32_t>(i) * 0x4000 : 0x4000;
            pages[i] = std::make_unique<std::uint8_t[]>(bytes);
            std::fill_n(pages[i].get(), bytes, std::uint8_t{0});
            page_ptrs[i] = pages[i].get();
        }
        blocks = page_ptrs.data();
    }

    ProgramView view() {
        return {hash, size, &blocks, this};
    }
};

int main() {
    {
        auto pattern = parse_pattern("AA  bb ? ?? 0f");
        check(pattern && pattern->size() == 5);
        check((*pattern)[0].value == 0xaa && !(*pattern)[0].wildcard);
        check((*pattern)[2].wildcard && (*pattern)[3].wildcard);
        check(!parse_pattern("AA B"));
        check(!parse_pattern("GG"));
        check(!parse_pattern(""));
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][0x3ffe] = 0xaa;
        program.pages[0][0x3fff] = 0xbb;
        program.pages[1][0] = 0xcc;
        const auto original_blocks = program.blocks;
        auto added = patches.add(program.hash, "cross_page", "AA BB CC", 1, {0x11, 0x22});
        check(added && patches.patch_count() == 1);
        check(patches.set_enabled(added.id, true) == PatchError::Ok);
        const auto token = patches.on_vm_enter(program.view());
        check(token != 0);
        check(program.blocks != original_blocks);
        check(program.blocks[0][0x3ffe] == 0xaa);
        check(program.blocks[0][0x3fff] == 0x11);
        check(program.blocks[1][0] == 0x22);
        check(program.pages[0][0x3fff] == 0xbb && program.pages[1][0] == 0xcc);
        check(patches.set_enabled(added.id, false) == PatchError::Busy);
        const auto nested = patches.on_vm_enter(program.view());
        check(nested != 0);
        patches.on_vm_leave(nested);
        check(program.blocks != original_blocks);
        patches.on_vm_leave(token);
        check(program.blocks == original_blocks);
        check(patches.set_enabled(added.id, false) == PatchError::Ok);
        const auto second = patches.on_vm_enter(program.view());
        check(second == 0);
        check(program.blocks == original_blocks);
        check(program.pages[0][0x3fff] == 0xbb && program.pages[1][0] == 0xcc);
        check(patches.remove(added.id) == PatchError::Ok);
        check(patches.patch_count() == 0);
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][40] = 0x33;
        program.pages[0][41] = 0x44;
        program.pages[0][70] = 0x33;
        program.pages[0][71] = 0x44;
        auto added = patches.add(program.hash, "ambiguous", "33 44", 0, {0xff});
        check(added && patches.set_enabled(added.id, true) == PatchError::Ok);
        const auto original_blocks = program.blocks;
        check(patches.on_vm_enter(program.view()) == 0);
        check(program.blocks == original_blocks);
        check(program.pages[0][40] == 0x33 && program.pages[0][70] == 0x33);
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][100] = 0x51;
        program.pages[0][101] = 0x52;
        auto added = patches.add(program.hash, "out_of_bounds", "51 52", 0x7fffffff, {0x99});
        check(added && patches.set_enabled(added.id, true) == PatchError::Ok);
        const auto original_blocks = program.blocks;
        check(patches.on_vm_enter(program.view()) == 0);
        check(program.blocks == original_blocks);
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][200] = 0x61;
        program.pages[0][201] = 0x62;
        program.pages[0][202] = 0x63;
        auto first = patches.add(program.hash, "first", "61 62", 0, {0x90, 0x91});
        auto second = patches.add(program.hash, "second", "62 63", 0, {0x92});
        check(first && second);
        check(patches.set_enabled(first.id, true) == PatchError::Ok);
        check(patches.set_enabled(second.id, true) == PatchError::Ok);
        const auto original_blocks = program.blocks;
        check(patches.on_vm_enter(program.view()) == 0);
        check(program.blocks == original_blocks);
        check(program.pages[0][200] == 0x61 && program.pages[0][201] == 0x62);
    }


    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][0] = 0xa1;
        program.pages[0][1] = 0xa2;
        program.pages[0][4] = 0xcc;
        program.pages[0][5] = 0xdd;
        auto first = patches.add(program.hash, "rewrite_signature", "A1 A2", 4, {0x00, 0x00});
        auto second = patches.add(program.hash, "stable_signature", "CC DD", 2, {0xee, 0xff});
        check(first && second);
        check(patches.set_enabled(first.id, true) == PatchError::Ok);
        check(patches.set_enabled(second.id, true) == PatchError::Ok);
        const auto token = patches.on_vm_enter(program.view());
        check(token != 0);
        check(program.blocks[0][4] == 0x00 && program.blocks[0][5] == 0x00);
        check(program.blocks[0][6] == 0xee && program.blocks[0][7] == 0xff);
        patches.on_vm_leave(token);
        check(patches.set_enabled(first.id, false) == PatchError::Ok);
        check(patches.set_enabled(second.id, false) == PatchError::Ok);
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][10] = 0xab;
        program.pages[0][11] = 0xcd;
        auto added = patches.add(program.hash, "thread_gate", "AB CD", 0, {0x90});
        check(added && patches.set_enabled(added.id, true) == PatchError::Ok);
        const auto token = patches.on_vm_enter(program.view());
        check(token != 0);
        std::uint64_t other_token = 1;
        std::thread other([&] { other_token = patches.on_vm_enter(program.view()); });
        other.join();
        check(other_token == 0);
        patches.on_vm_leave(token);
    }

    {
        PatchManager patches;
        TestProgram program;
        program.pages[0][20] = 0x71;
        program.pages[0][21] = 0x72;
        auto added = patches.add(program.hash, "program_refresh", "71 72", 0, {0xaa});
        check(added && patches.set_enabled(added.id, true) == PatchError::Ok);
        const auto first = patches.on_vm_enter(program.view());
        check(first != 0);
        patches.on_vm_leave(first);
        program.pages[0][21] = 0x73;
        check(patches.on_vm_enter(program.view()) == 0);
        check(program.blocks[0][20] == 0x71 && program.blocks[0][21] == 0x73);
    }

    {
        PatchManager patches;
        auto empty = patches.add(0, "bad", "AA", 0, {0x90});
        check(empty.error == PatchError::InvalidArgument);
        auto added = patches.add(7, "valid", "AA", 0, {0x90});
        check(static_cast<bool>(added));
        auto duplicate = patches.add(7, "valid", "AA", 0, {0x91});
        check(duplicate.error == PatchError::DuplicateName);
        check(patches.remove(added.id) == PatchError::Ok);
        check(patches.remove(added.id) == PatchError::NotFound);
    }
    return 0;
}
