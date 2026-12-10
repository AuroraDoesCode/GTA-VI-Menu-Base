---@meta
-- Editor-only definitions for modules shipped in the cross-game SDK addon.
---@class AuroraVec3
---@field x number
---@field y number
---@field z number

---@class AuroraTypesModule
---@field vec3 fun(x:number,y:number,z:number):AuroraVec3
---@field add fun(a:AuroraVec3,b:AuroraVec3):AuroraVec3
---@field sub fun(a:AuroraVec3,b:AuroraVec3):AuroraVec3
---@field scale fun(a:AuroraVec3,s:number):AuroraVec3
---@field dot fun(a:AuroraVec3,b:AuroraVec3):number
---@field cross fun(a:AuroraVec3,b:AuroraVec3):AuroraVec3
---@field length fun(a:AuroraVec3):number
---@field distance fun(a:AuroraVec3,b:AuroraVec3):number
---@field normalize fun(a:AuroraVec3):(AuroraVec3|nil),string|nil
---@field lerp fun(a:AuroraVec3,b:AuroraVec3,t:number):AuroraVec3

---@class AuroraEnumsModule
---@field source fun():table
---@field get fun(group:string,name:string):integer|nil
---@field groups fun():string[]
---@field list fun(group:string):(table<string,integer>|nil),string|nil

---@class AuroraNativeCompatModule
---@field inspect fun(name:string):(table|nil),string|nil
