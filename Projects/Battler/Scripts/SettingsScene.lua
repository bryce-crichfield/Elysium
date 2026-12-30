---@type SceneScript
-- Settings: the mixer channels' volumes and antialiasing. The layout is Scenes/Settings.xml
-- (Slider, Checkbox and Button placements); this binds them by their placement ids.
local Music = require("Scripts/Menu/Music")
local Settings = require("Scripts/Menu/Settings")
local Widgets = require("Scripts/Components/Widgets")
local Sfx = require("Scripts/Menu/Sfx")

local SettingsScene = {}

function SettingsScene:Initialize()
    self.changed = false
    local function BindVolume(id, key)
        Widgets.Bind(id, function() return Settings[key] end, function(v)
            Settings.SetVolume(key, v)
            self.changed = true
        end)
    end
    Music.Play(Music.MENU)
    BindVolume("MasterVolume", "masterVolume")
    BindVolume("MusicVolume", "musicVolume")
    BindVolume("EffectsVolume", "effectsVolume")
    BindVolume("AmbientVolume", "ambientVolume")
    BindVolume("DialogueVolume", "dialogueVolume")
    Widgets.Bind("Msaa", IsMsaaEnabled, function(on)
        SetMsaaEnabled(on)
        self.changed = true
    end)
    Widgets.BindButton("Back", function() SceneReplace("MainMenu") end)
end

function SettingsScene:Update(dt)
    Widgets.CenterLayout("Background")
    -- Once per change: a slider being dragged is still changing.
    if self.changed and not IsMouseButtonDown(MOUSE_LEFT) then
        Settings.Store()
        self.changed = false
    end
end

function SettingsScene:Render() end

function SettingsScene:OnEvent(event)
    if event.type == "KeyPressed" and event.key == KEY_ESCAPE then
        Sfx.Play(Sfx.CANCEL)
        SceneReplace("MainMenu")
        return true
    end
    return false
end

return SettingsScene
