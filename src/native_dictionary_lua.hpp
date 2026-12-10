#pragma once
#include "native_dictionary.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}
namespace aurora::native_dictionary {
// Metadata results are copies. No native handlers, addresses or execution access.
inline void push_entry(lua_State* s, const NativeEntry& e) {
    lua_createtable(s, 0, 6);
    auto field = [&](const char* key, const char* value) { if (value) { lua_pushstring(s, value); lua_setfield(s, -2, key); } };
    field("namespace", e.name_space); field("name", e.name); field("hash", e.hash);
    field("return_type", e.return_type); field("wrapper_of", e.wrapper_of);
    lua_newtable(s);
    std::string_view params(e.parameters);
    lua_Integer index = 1;
    while (!params.empty()) {
        auto line_end = params.find('\n');
        auto line = params.substr(0, line_end);
        auto tab = line.find('\t');
        lua_createtable(s, 0, 2);
        lua_pushlstring(s, line.data(), tab); lua_setfield(s, -2, "type");
        lua_pushlstring(s, line.data() + tab + 1, line.size() - tab - 1); lua_setfield(s, -2, "name");
        lua_rawseti(s, -2, index++);
        params.remove_prefix(line_end + 1);
    }
    lua_setfield(s, -2, "params");
}
inline std::string_view check_query(lua_State* s, int index) {
    std::size_t size = 0;
    const char* text = luaL_checklstring(s, index, &size);
    if (size > 128 || std::string_view(text, size).find('\0') != std::string_view::npos)
        luaL_argerror(s, index, "expected text of at most 128 bytes without NUL");
    return {text, size};
}
inline int page(lua_State* s, GameTarget target, bool search) {
    const int base = search ? 2 : 1;
    auto offset = luaL_optinteger(s, base, 0);
    auto limit = luaL_optinteger(s, base+1, 32);
    if (offset < 0) return luaL_argerror(s, base, "offset must be nonnegative");
    if (limit < 1 || limit > 64) return luaL_argerror(s, base+1, "limit must be 1..64");
    const auto query = search ? check_query(s, 1) : (lua_isnoneornil(s,3) ? std::string_view{} : check_query(s,3));
    lua_createtable(s, static_cast<int>(limit), 0);
    lua_Integer total = 0, emitted = 0;
    for (const auto& e : entries(target)) {
        if (!(search ? search_matches(e, query) : (query.empty() || equal(e.name_space, query)))) continue;
        if (total >= offset && emitted < limit) { push_entry(s, e); lua_rawseti(s, -2, ++emitted); }
        ++total;
    }
    lua_pushinteger(s, total);
    if (emitted && offset + emitted < total) lua_pushinteger(s, offset + emitted); else lua_pushnil(s);
    return 3;
}
inline int lookup(lua_State* s, GameTarget target, bool by_hash, bool existence = false) {
    const auto query = check_query(s, 1);
    const NativeEntry* found = nullptr;
    for (const auto& e : entries(target)) {
        if (!(by_hash ? hash_matches(e, query) : name_matches(e, query))) continue;
        if (existence) { lua_pushboolean(s, true); return 1; }
        if (found) { lua_pushnil(s); lua_pushliteral(s, "ambiguous reference"); return 2; }
        found = &e;
    }
    if (existence) { lua_pushboolean(s, false); return 1; }
    if (!found) { lua_pushnil(s); lua_pushliteral(s, "not found"); return 2; }
    push_entry(s, *found); return 1;
}
inline int signature(lua_State* s, GameTarget target) {
    const auto query = check_query(s, 1);
    const NativeEntry* found = nullptr;
    for (const auto& e : entries(target)) {
        if (!name_matches(e, query)) continue;
        if (found) { lua_pushnil(s); lua_pushliteral(s, "ambiguous reference"); return 2; }
        found = &e;
    }
    if (!found) { lua_pushnil(s); lua_pushliteral(s, "not found"); return 2; }
    luaL_Buffer b;
    luaL_buffinit(s, &b);
    luaL_addstring(&b, found->return_type); luaL_addchar(&b, ' ');
    luaL_addstring(&b, found->name_space); luaL_addstring(&b, "::");
    luaL_addstring(&b, found->name); luaL_addchar(&b, '(');
    std::string_view params(found->parameters);
    bool first = true;
    while (!params.empty()) {
        auto end = params.find('\n'); auto tab = params.find('\t');
        if (!first) luaL_addstring(&b, ", ");
        first = false;
        luaL_addlstring(&b, params.data(), tab); luaL_addchar(&b, ' ');
        luaL_addlstring(&b, params.data() + tab + 1, end - tab - 1);
        params.remove_prefix(end + 1);
    }
    luaL_addchar(&b, ')'); luaL_pushresult(&b); return 1;
}
inline int namespaces(lua_State* s, GameTarget target) {
    lua_newtable(s); std::string_view last; lua_Integer i = 0;
    for (const auto& e : entries(target)) {
        if (last == e.name_space) continue;
        last = e.name_space; lua_pushstring(s, e.name_space); lua_rawseti(s, -2, ++i);
    }
    return 1;
}
} // namespace aurora::native_dictionary
