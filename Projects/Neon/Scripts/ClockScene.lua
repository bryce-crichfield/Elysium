---@type SceneScript
-- Clock: six SegmentDigits and two SegmentColons in a housing, counting time since the scene
-- opened (Lua's os library isn't loaded, so there's no wall clock). The display boots with a
-- segment test, all 8s, before the count starts. Space blanks it and powers it back up.
local Segments = require("Scripts/Neon/Segments")

local Clock = {}

local BOOT = 1.2   -- seconds of the all-8s self test

function Clock:Initialize()
    self.time, self.boot, self.on = 0, 0, true
    self.digits, self.colons = {}, {}
    for k = 1, 6 do self.digits[k] = GetEntityByName("Digit" .. k) end
    for k = 1, 2 do self.colons[k] = GetEntityByName("Colon" .. k) end
end

function Clock:Text()
    if not self.on then return "      " end
    if self.boot < BOOT then return "888888" end
    local t = math.floor(self.time)
    return string.format("%02d%02d%02d", math.floor(t / 3600) % 100, math.floor(t / 60) % 60, t % 60)
end

function Clock:Update(dt)
    if self.on then
        self.boot = self.boot + dt
        if self.boot >= BOOT then self.time = self.time + dt end
    end
    local text = self:Text()
    for k, root in pairs(self.digits) do Segments.Digit(root, text:sub(k, k), dt, self.boot) end
    local colonOn = self.on and (self.boot < BOOT or (self.time % 1) < 0.5)
    for _, root in pairs(self.colons) do Segments.Colon(root, colonOn, dt, self.boot) end
end

function Clock:Render() end

function Clock:OnEvent(event)
    if event.type == "KeyPressed" and event.key == KEY_SPACE then
        self.on = not self.on
        if self.on then self.boot, self.time = 0, 0 end
        return true
    end
    return false
end

return Clock
