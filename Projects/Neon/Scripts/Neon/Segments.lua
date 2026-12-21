-- Drives Prefabs/SegmentDigit.xml and Prefabs/SegmentColon.xml: vector segments whose fill and
-- glow are pushed between dark and lit. Segments don't snap: they warm up and cool down
-- like a filament, and a lit segment flickers a little, so the display reads as hardware.
--
--   Segments.Digit(root, "7", dt, time)   -- each frame, for each digit
--   Segments.Colon(root, on, dt, time)
local Segments = {}

local NAMES = { "SegA", "SegB", "SegC", "SegD", "SegE", "SegF", "SegG" }

-- Which of a..g each character lights.
local GLYPHS = {
    ["0"] = "abcdef", ["1"] = "bc",     ["2"] = "abdeg",  ["3"] = "abcdg",  ["4"] = "bcfg",
    ["5"] = "acdfg",  ["6"] = "acdefg", ["7"] = "abc",    ["8"] = "abcdefg", ["9"] = "abcdfg",
    ["-"] = "g",      [" "] = "",       ["A"] = "abcefg", ["E"] = "adefg",   ["F"] = "aefg",
    ["H"] = "bcefg",  ["L"] = "def",    ["P"] = "abefg",  ["r"] = "eg",      ["o"] = "cdeg",
}

local WARM_UP, COOL_DOWN = 18, 6     -- per second; the filament heats faster than it fades
local GLOW_LIT = 0.5   -- additive over the lit fill too, so keep it low or it blows out
local FLICKER = 0.08

Segments.LIT = { r = 255, g = 92, b = 40, a = 255 }
Segments.DARK = { r = 28, g = 10, b = 9, a = 255 }

local heat = {}   -- segment entity -> 0..1

local function Lerp(a, b, k) return a + (b - a) * k end
local function Mix(c1, c2, k)
    return { r = math.floor(Lerp(c1.r, c2.r, k)), g = math.floor(Lerp(c1.g, c2.g, k)),
             b = math.floor(Lerp(c1.b, c2.b, k)), a = 255 }
end

local function Child(root, name)
    for _, e in ipairs(GetChildren(root)) do
        local n = GetComponent(e, "Name")
        if n and n.name:sub(-#name) == name then return e end
    end
    return nil
end

-- A segment is two entities: its fill on the scene's "ui" layer, and "<name>Glow" on an
-- additive layer above it, so halos sum the same in any draw order and bleed over unlit neighbours.
local function Drive(root, name, on, dt, time)
    local fill = Child(root, name)
    if not fill then return end
    local h = heat[fill] or 0
    local rate = on and WARM_UP or COOL_DOWN
    h = Lerp(h, on and 1 or 0, 1 - math.exp(-rate * dt))
    heat[fill] = h

    local fillMat = GetComponent(fill, "Material")
    local flat = fillMat and fillMat:Layer("Flat")
    if flat then flat:Set("uColor", Mix(Segments.DARK, Segments.LIT, h)) end

    local halo = Child(root, name .. "Glow")
    local haloMat = halo and GetComponent(halo, "Material")
    local glow = haloMat and haloMat:Layer("Glow")
    -- Each segment flickers on its own phase, seeded by its entity id.
    local flicker = 1 + FLICKER * math.sin(time * 37 + fill * 1.7) * math.sin(time * 5.3 + fill)
    if glow then glow:Set("uIntensity", h * h * GLOW_LIT * flicker) end
end

function Segments.Digit(root, char, dt, time)
    local lit = GLYPHS[char] or ""
    for k, name in ipairs(NAMES) do
        Drive(root, name, lit:find(string.char(96 + k), 1, true) ~= nil, dt, time)
    end
end

function Segments.Colon(root, on, dt, time)
    for _, name in ipairs({ "DotTop", "DotBottom" }) do
        Drive(root, name, on, dt, time)
    end
end

return Segments
