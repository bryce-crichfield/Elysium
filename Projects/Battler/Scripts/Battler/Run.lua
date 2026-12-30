-- An adventure: the state that outlives any one scene. It starts in the Town, whose Portal
-- leads to the next encounter from ENCOUNTERS; walking through plays it in the Battle scene.
-- Win or lose, the party comes back to the Town: a win deals a new encounter and leaves the party
-- as the fight did, a loss leaves the same one waiting for a rested party. Contracts will choose
-- the encounter later.
--
-- Its progress is Save.Run, committed at each step, so it can be picked up again after quitting:
--   { next = encounter id, wins, at = { x, y }, party = { [class id] = health left } }
-- Run.Active() is false outside one (Skirmish, Versus), and the Battle then plays its default
-- encounter. A fight itself isn't saved: quitting one leads back to the Town before it.
local Run = {}

Run.PARTY = { "Knight", "Archer", "Wizard" }   -- the heroes, in their HeroN spawn order

-- Every encounter there is. `prefab` lays out the room and its spawn points (see
-- Prefabs/Encounters); `intro` is the flavour shown on stepping into the Portal.
Run.ENCOUNTERS = {
    { id = "Crypt", title = "The Crypt", prefab = "Prefabs/Encounters/Crypt.xml",
      intro = "Knights have made camp among the tombs. They reach for their blades." },
    { id = "Hall", title = "The Pillared Hall", prefab = "Prefabs/Encounters/Hall.xml",
      intro = "Bowstrings creak on the dais. A voice calls: \"No further.\"" },
}
Run.DEFAULT = Run.ENCOUNTERS[1]

local active, fighting = false, false

local function Find(id)
    for _, e in ipairs(Run.ENCOUNTERS) do if e.id == id then return e end end
    return nil
end

-- A random encounter's id, other than `last` while there's a choice.
local function Deal(last)
    local pool = {}
    for _, e in ipairs(Run.ENCOUNTERS) do if e.id ~= last then pool[#pool + 1] = e.id end end
    if #pool == 0 then return last end
    return pool[Random(1, #pool)]
end

-- Starts over, in place of any saved adventure.
function Run.New()
    active, fighting = true, false
    Save.Run = { next = Deal(), wins = 0, party = {} }
    SaveCommit()
end

function Run.Saved() return Save.Run ~= nil end

-- Picks up the saved adventure, or starts one.
function Run.Resume()
    if not Run.Saved() then Run.New() end
    active, fighting = true, false
end

-- Leaves the adventure, which stays saved.
function Run.Leave() active, fighting = false, false end

function Run.Active() return active end
function Run.Next() return Find(Save.Run.next) or Run.DEFAULT end
function Run.Wins() return Save.Run.wins end

-- Where the party stood when it last went into the Portal, or nil.
function Run.At() return Save.Run.at end

-- Into the Portal; `at` is where the party stood, to come back to after.
function Run.Enter(at)
    fighting = true
    Save.Run.at = at
    SaveCommit()
end

-- The encounter the Battle should play: the one being fought, else the default.
function Run.Encounter() return fighting and Run.Next() or Run.DEFAULT end

-- Gives a party member just spawned the health it has left.
function Run.Restore(u)
    local hp = Save.Run.party[u.classId]
    if hp then u.hp = math.min(hp, u.maxHp) end
    u.shownHp = u.hp
end

-- The fight was won: `party` keeps the health it has left, the fallen getting up with 1.
function Run.Won(party)
    fighting = false
    for _, u in ipairs(party) do Save.Run.party[u.classId] = math.max(1, u.hp) end
    Save.Run.wins = Save.Run.wins + 1
    Save.Run.next = Deal(Save.Run.next)
    SaveCommit()
end

-- The fight was lost: the party rests, and the same encounter still waits.
function Run.Lost()
    fighting = false
    Save.Run.party = {}
    SaveCommit()
end

return Run
