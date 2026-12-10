-- Metadata only. Does not dispatch to engine natives.
local M = {}
function M.inspect(name)
    assert(type(name)=='string' and #name<=128, 'expected native reference name')
    local entry, reason=g_natives.find(name)
    if not entry then return nil, reason end
    local signature=g_natives.signature(entry.namespace .. '::' .. entry.name)
    local binding=type(g_natives.binding)=='function' and g_natives.binding(entry.namespace .. '::' .. entry.name) or nil
    return {edition=game.edition(), game=game.title(), reference=entry, signature=signature,
        binding_kind=binding and binding.kind or 'unknown', runtime_verified=false}
end
return M
