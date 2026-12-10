#pragma once

namespace aurora::script_reference {
// Offline symbolic reference documents only. No process or engine access.
inline constexpr char bootstrap[] = R"lua(
local function checked_text(value, limit)
    assert(type(value)=='string' and #value>0 and #value<=limit
        and not value:find('\0',1,true), 'invalid reference text')
    return value
end
local function optional_text(value, limit)
    if value==nil then return '' end
    return checked_text(value, limit)
end
local function copy(row)
    return {name=row.name, type=row.type, script=row.script, description=row.description}
end
local function catalog(is_local)
    local rows, edition, build, source = {}, nil, nil, nil
    local api = {}
    function api.load_reference(document)
        assert(type(document)=='table', 'expected reference document')
        local e = document.edition
        assert(e=='legacy' or e=='enhanced', 'expected GTA V edition')
        local b=checked_text(document.build,64)
        local s=checked_text(document.source,160)
        local input=document.entries
        assert(type(input)=='table' and #input<=256, 'expected up to 256 reference entries')
        local replacement, seen = {}, {}
        for i=1,#input do
            local item=input[i]
            assert(type(item)=='table', 'expected reference entry')
            local n=checked_text(item.name,96)
            local t=checked_text(item.type,64)
            local script=is_local and checked_text(item.script,96) or ''
            local key=script..'\0'..n
            assert(not seen[key], 'duplicate symbolic reference')
            seen[key]=true
            replacement[i]={name=n,type=t,script=script,description=optional_text(item.description,256)}
        end
        rows, edition, build, source = replacement,e,b,s
        return #rows
    end
    function api.clear() rows,edition,build,source={},nil,nil,nil end
    function api.source()
        return {mode='offline-reference', edition=edition, build=build, source=source,
            matches_edition=edition~=nil and edition==game.edition(), live=false}
    end
    function api.count() return #rows end
    local function page(query, offset, limit, script)
        assert(query==nil or (type(query)=='string' and #query<=96), 'invalid search')
        assert(offset==nil or (math.type(offset)=='integer' and offset>=0), 'invalid offset')
        assert(limit==nil or (math.type(limit)=='integer' and limit>=1 and limit<=64), 'invalid limit')
        assert(script==nil or (is_local and type(script)=='string' and #script<=96), 'invalid script filter')
        query,offset,limit=string.lower(query or ''),offset or 0,limit or 32
        local out, matched = {},0
        for _,row in ipairs(rows) do
            if (script==nil or row.script==script) and (query=='' or row.name:lower():find(query,1,true)
                or row.description:lower():find(query,1,true)) then
                matched=matched+1
                if matched>offset and #out<limit then out[#out+1]=copy(row) end
            end
        end
        return out,matched
    end
    function api.list(offset,limit,script) return page(nil,offset,limit,script) end
    function api.search(query,offset,limit,script) return page(query,offset,limit,script) end
    function api.find(name,script)
        checked_text(name,96)
        if is_local then checked_text(script,96) else assert(script==nil,'globals do not take a script filter') end
        for _,row in ipairs(rows) do
            if row.name==name and (not is_local or row.script==script) then return copy(row) end
        end
        return nil
    end
    return api
end
g_globals = catalog(false)
g_locals = catalog(true)
)lua";
} // namespace aurora::script_reference
