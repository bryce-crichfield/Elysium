-- The cards and the decks units start with (Data/Cards.xml, Data/Decks.xml), and a unit's piles
-- (draw, hand, discard). Everything random goes through a seeded generator, so both sides
-- of a versus game shuffle the same way (lockstep).
--
-- A card costs mana (`cost`), paid from its user's crystals. Walking and the basic attack aren't
-- cards: they cost stamina (Scripts/Battler/Rules.lua).
local Rules = require("Scripts/Battler/Rules")

local Cards = {}

Cards.HAND_START = 3
Cards.HAND_MAX = 10

-- The card `id` from its data, or nil if it's no use: these files are meant to be edited.
local function LoadCard(id, data)
    local effects = data.Effects or {}
    if #effects == 0 then
        Log("Cards.xml: " .. id .. " has no effects")
        return nil
    end
    for _, effect in ipairs(effects) do
        if not Rules.EFFECTS[effect.type] or type(effect.amount) ~= "number" then
            Log("Cards.xml: " .. id .. " has an effect with no amount or an unknown type: " .. tostring(effect.type))
            return nil
        end
    end
    return {
        id = id, name = tostring(data.name or id), text = tostring(data.text or ""), cost = data.cost or 0,
        range = { data.minRange or 0, data.maxRange or 1 }, splash = data.splash or 0, effects = effects,
        art = data.art, projectile = data.projectile, castSound = data.castSound, impactSound = data.impactSound,
    }
end

Cards.Catalog = {}
for id, data in pairs(Data.Cards) do Cards.Catalog[id] = LoadCard(id, data) end

-- Deck name -> card id -> how many.
Cards.Decks = {}
for name, counts in pairs(Data.Decks) do
    local deck = {}
    for id, count in pairs(counts) do
        if Cards.Catalog[id] then deck[id] = count else Log("Decks.xml: " .. name .. " has no such card: " .. id) end
    end
    Cards.Decks[name] = deck
end

-- --- Random ---------------------------------------------------------------------------------

-- A small generator both sides of a versus game step identically from the same seed.
function Cards.NewRng(seed)
    local state = math.floor(seed) % 2147483647
    if state <= 0 then state = state + 2147483646 end
    return function(n)  -- an integer in [1, n]
        state = (state * 48271) % 2147483647
        return state % n + 1
    end
end

local function Shuffle(list, rng)
    for i = #list, 2, -1 do
        local j = rng(i)
        list[i], list[j] = list[j], list[i]
    end
end

-- --- Piles ----------------------------------------------------------------------------------

-- A unit's piles from its class's deck, shuffled, with the opening hand drawn.
function Cards.NewPiles(deckName, rng)
    local piles = { draw = {}, hand = {}, discard = {} }
    local ids = {}
    for id in pairs(Cards.Decks[deckName]) do ids[#ids + 1] = id end
    table.sort(ids)  -- pairs order isn't fixed; the deck must be built the same everywhere
    for _, id in ipairs(ids) do
        for _ = 1, Cards.Decks[deckName][id] do piles.draw[#piles.draw + 1] = Cards.Catalog[id] end
    end
    Shuffle(piles.draw, rng)
    Cards.Draw(piles, Cards.HAND_START, rng)
    return piles
end

-- Draws `count` cards, shuffling the discard back in when the draw pile runs out. A card drawn
-- into a full hand is burned (discarded).
function Cards.Draw(piles, count, rng)
    for _ = 1, count do
        if #piles.draw == 0 then
            if #piles.discard == 0 then return end
            piles.draw, piles.discard = piles.discard, {}
            Shuffle(piles.draw, rng)
        end
        local card = table.remove(piles.draw)
        if #piles.hand < Cards.HAND_MAX then
            piles.hand[#piles.hand + 1] = card
        else
            piles.discard[#piles.discard + 1] = card
        end
    end
end

-- Moves the card in hand slot `slot` to the discard pile and returns it.
function Cards.Discard(piles, slot)
    local card = table.remove(piles.hand, slot)
    if card then piles.discard[#piles.discard + 1] = card end
    return card
end

-- --- Costs ----------------------------------------------------------------------------------

function Cards.Cost(card) return card.cost or 0 end

-- Whether `u` has the mana for `card` now.
function Cards.Affordable(u, card) return Cards.Cost(card) <= u.mana end

function Cards.Pay(u, card) u.mana = u.mana - Cards.Cost(card) end

return Cards
