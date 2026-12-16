---@type EntityScript
---@class Hand
-- Prefabs/Hand.xml: a hand of cards on a wheel along the bottom of the screen. It spawns its
-- own cards (Prefabs/Card.xml) and binds each one's view; the scene only says what's in it:
--
--   Widgets.BindView("Hand", {
--       show = function() return { cards = {...}, faceUp = true, owner = "Knight" } end,
--                                                    -- or nil: no hand shown
--       playable = function(slot) return true end,   -- (optional) can be paid for now
--       chosen = function() return slot end,         -- (optional) the card being played
--       hidden = function() return true end,         -- (optional) the hand slides out of view
--       peek = function() return true end,           -- (optional) it sinks to just its top edges
--       onPlay = function(slot) end,                 -- a face-up card clicked
--       flights = {},                                -- see below
--   })
--
-- Up to VISIBLE cards sit on the wheel; the mouse wheel over the hand turns it to the rest.
-- Hovering a card lifts it out, full size, over the others. The chosen card flies out of the
-- hand to wait off to the side (HELD); put back (chosen goes nil) it flies home. Played, the
-- scene removes it from the cards and pushes { slot = i, faceDown = bool } onto `flights`: that
-- card flies to the middle of the screen, jiggles, turns over (if it was face down) as it
-- grows for a look, then burns away in a burst (Timelines/CardCast.xml). The hand sets the
-- flight's `released` once it starts burning (or at once, if it had no such card), which is
-- when the play should land.
--
-- Each card comes in a Prefabs/CardSlot.xml: a pivot at its middle, which is what the hand moves
-- and scales, so a card grows and squashes about its middle.
local Widgets = require("Scripts/Components/Widgets")

local Hand = {}

local SLOT = "Prefabs/CardSlot.xml"
local W, H = 140, 200        -- the card prefab's size
local VISIBLE = 7
local SPACING = 108          -- between neighbours on the wheel
local ARC = 7                -- how far a card drops per step from the middle, squared
local SHRINK = 0.04          -- how much smaller per step from the middle
local PREVIEW = 1.4          -- the hovered card's scale
local MARGIN = 8
local HELD = { x = 1060, y = 380, s = 1.2 }   -- where the chosen card waits for its target
local DROP = 330             -- how far the hand slides down out of view
local PEEK = 36              -- how much of the cards' tops shows while peeking
local CAST = "Timelines/CardCast.xml"

local function Clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end

function Hand:Initialize(entity)
    self.id = Widgets.PlacementId(entity)
    self.slots = {}   -- { entity, id, view, x, y, s }: the spawned cards, reused as the hand changes
    self.scroll, self.scrollTarget = nil, nil
    self.owner = nil
    self.drop = 0
    self.flying = {}  -- { slot, flight, id }: played cards on their way out, id their CAST
end

-- Played cards: the card in `slot` leaves the hand's slots (so the rest still line up with
-- the cards) and puts on its show (Hand:Fly); then it's a spare slot again.
function Hand:Launch(flights)
    while #flights > 0 do
        local f = table.remove(flights, 1)
        local slot = table.remove(self.slots, f.slot)
        if slot and slot.view.card then
            slot.view.chosen, slot.view.top, slot.view.hover, slot.view.hidden = false, true, false, false
            slot.view.faceUp = not f.faceDown
            local sw, sh = GetScreenSize()
            local id = TimelinePlay(slot.pivot, CAST, {
                StartX = slot.x + W * slot.s / 2, StartY = slot.y + H * slot.s / 2, StartScale = slot.s,
                CenterX = sw / 2, CenterY = sh / 2 - 30,
                RevealWidth = f.faceDown and 0 or nil,
            })
            self.flying[#self.flying + 1] = { slot = slot, flight = f, id = id }
        else
            if slot then self.slots[#self.slots + 1] = slot end
            f.released = true
        end
    end
end

-- Where a slot's card sits: its top-left (x, y) at scale s, by its pivot.
local function Place(slot, x, y, s)
    local pt = GetComponent(slot.pivot, "Transform")
    if pt then pt.localX, pt.localY, pt.localScaleX, pt.localScaleY = x + W * s / 2, y + H * s / 2, s, s end
end

function Hand:Fly()
    for i = #self.flying, 1, -1 do
        local f = self.flying[i]
        local slot, view = f.slot, f.slot.view
        if TimelineFired(slot.pivot, f.id, "Reveal") then view.faceUp = true end
        if TimelineFired(slot.pivot, f.id, "Released") then f.flight.released = true end
        if TimelineDone(slot.pivot, f.id) then
            view.hidden, view.card = true, nil
            -- It eases back from wherever the show left it, at its full width.
            local pt = GetComponent(slot.pivot, "Transform")
            if pt then
                slot.s = pt.localScaleY
                slot.x, slot.y = pt.localX - W * slot.s / 2, pt.localY - H * slot.s / 2
                Place(slot, slot.x, slot.y, slot.s)
            end
            table.remove(self.flying, i)
            self.slots[#self.slots + 1] = slot
        end
    end
end

-- The spawned card for slot i, spawning it on first use.
function Hand:Slot(i, ax, ay)
    local slot = self.slots[i]
    if slot then return slot end
    local pivot = SpawnPrefab(SLOT)
    local e = pivot and Widgets.Child(pivot, "Card")
    if not e then return nil end
    local _, sh = GetScreenSize()
    slot = { entity = e, pivot = pivot, id = Widgets.PlacementId(e), view = { hidden = true }, x = ax - W / 2, y = sh, s = 1 }
    Place(slot, slot.x, slot.y, slot.s)
    Widgets.BindView(slot.id, slot.view)
    self.slots[i] = slot
    return slot
end

function Hand:Update(entity, dt)
    local SCREEN_W, SCREEN_H = GetScreenSize()
    local binding = self.id and Widgets.Binding(self.id)
    local info = binding and binding.show and binding.show()
    local t = GetComponent(entity, "Transform")
    local ax, ay = t.worldX, t.worldY
    local cards = info and info.cards or {}
    local n = #cards
    if binding and binding.flights then self:Launch(binding.flights) end
    self:Fly()
    local hidden = binding and binding.hidden and binding.hidden() or false
    local peek = not hidden and binding and binding.peek and binding.peek() or false
    self.drop = Widgets.Ease(self.drop, hidden and DROP or peek and (SCREEN_H - PEEK - ay) or 0, 10, dt)
    hidden = hidden or peek  -- either way, nothing to hover or click

    for _, child in ipairs(GetChildren(entity)) do
        local layer = GetComponent(child, "Layer")
        if layer then layer.isVisible = info ~= nil end
    end

    -- A new owner starts with the wheel in the middle of their hand.
    local lo, hi = (n + 1) / 2, (n + 1) / 2
    if n > VISIBLE then lo, hi = (VISIBLE + 1) / 2, n - (VISIBLE - 1) / 2 end
    if not info or info.owner ~= self.owner then
        self.owner = info and info.owner
        self.scroll, self.scrollTarget = lo, lo
    end

    -- Where each card sits on the wheel, before any hover: the pointer and clicks test these,
    -- so a card lifting out doesn't change which one is under the pointer.
    local m = GetMousePosition()
    local base, over, hovered, hoveredDx = {}, false, nil, 1e9
    for i = 1, n do
        local d = i - self.scroll
        local s = 1 - math.min(math.abs(d), 4) * SHRINK
        local cx = ax + d * SPACING
        local b = { x = cx - W * s / 2, y = ay + d * d * ARC + self.drop, s = s, cx = cx, shown = math.abs(d) <= VISIBLE / 2 + 0.05 }
        base[i] = b
        if b.shown and not hidden and Widgets.Inside(m, b.x, b.y, W * s, H * s) then
            over = true
            if math.abs(m.x - cx) < hoveredDx then hovered, hoveredDx = i, math.abs(m.x - cx) end
        end
    end

    -- The mouse wheel over the hand turns it (and not the camera: the pointer is over the UI).
    Widgets.SetHovered(self.id, over)
    if over and n > VISIBLE then
        local wheel = GetMouseWheelMove()
        if wheel ~= 0 then self.scrollTarget = self.scrollTarget - wheel end
    end
    self.scrollTarget = Clamp(self.scrollTarget, lo, hi)
    self.scroll = Widgets.Ease(self.scroll, self.scrollTarget, 14, dt)

    local chosen = binding and binding.chosen and binding.chosen()
    -- Spawning fills self.slots in order; flown-out slots wait at the end as spares.
    for i = 1, math.max(n, #self.slots) do
        local slot = i <= n and self:Slot(i, ax, ay) or self.slots[i]
        if slot then
            local view, b = slot.view, base[i]
            if i > n then
                view.hidden, view.card = true, nil
            else
                local tx, ty, ts = b.x, b.y, b.s
                if i == hovered then
                    ts = PREVIEW
                    tx = Clamp(b.cx - W * ts / 2, MARGIN, SCREEN_W - W * ts - MARGIN)
                    ty = SCREEN_H - H * ts - MARGIN
                elseif i == chosen then
                    tx, ty, ts = HELD.x + SCREEN_W - (GetLayoutSize()), HELD.y, HELD.s  -- kept to the right edge
                end
                slot.x = Widgets.Ease(slot.x, tx, 16, dt)
                slot.y = Widgets.Ease(slot.y, ty, 16, dt)
                slot.s = Widgets.Ease(slot.s, ts, 16, dt)
                Place(slot, slot.x, slot.y, slot.s)
                local layer = GetComponent(slot.entity, "Layer")
                if layer then layer.drawOrder = i end  -- each card paints whole, left under right

                view.card = cards[i]
                view.faceUp = info.faceUp
                view.hidden = not b.shown and i ~= chosen
                view.hover = i == hovered
                view.chosen = i == chosen
                view.top = i == hovered or i == chosen
                view.playable = not binding.playable or binding.playable(i)
            end
        end
    end

    if hovered and not hidden and info.faceUp and binding.onPlay and IsMouseButtonPressed(MOUSE_LEFT) then
        binding.onPlay(hovered)
    end

    if info then
        local left = math.max(0, math.ceil(self.scroll - (VISIBLE + 1) / 2 - 0.05))
        local right = math.max(0, math.ceil(n - self.scroll - (VISIBLE - 1) / 2 - 0.05))
        Widgets.ChildText(entity, "LeftMore", left > 0 and ("< " .. left) or "")
        Widgets.ChildText(entity, "RightMore", right > 0 and (right .. " >") or "")
    end
end

return Hand
