-- Player settings, shared by every scene and kept in Save.Settings. Volumes are 0..1, one per
-- mixer channel.
local DEFAULTS = {
    masterVolume = 0.8,
    musicVolume = 0.7,
    effectsVolume = 0.8,
    ambientVolume = 0.8,
    dialogueVolume = 1.0,
    joinAddress = "127.0.0.1",   -- the Versus lobby's address box
}

local Settings = {}
for key, default in pairs(DEFAULTS) do
    local saved = Save.Settings and Save.Settings[key]
    Settings[key] = saved == nil and default or saved
end

-- Each volume setting and the mixer channel it drives.
Settings.CHANNELS = {
    masterVolume = CHANNEL_MASTER,
    musicVolume = CHANNEL_MUSIC,
    effectsVolume = CHANNEL_EFFECTS,
    ambientVolume = CHANNEL_AMBIENT,
    dialogueVolume = CHANNEL_DIALOGUE,
}

-- Sets a volume and its channel.
function Settings.SetVolume(key, v)
    Settings[key] = v
    SetChannelVolume(Settings.CHANNELS[key], v)
end

-- Stores the settings as they are now, antialiasing included.
function Settings.Store()
    Save.Settings = { msaa = IsMsaaEnabled() }
    for key in pairs(DEFAULTS) do Save.Settings[key] = Settings[key] end
    SaveCommit()
end

-- Pushes the settings to the engine, which starts every channel at 1.
function Settings.Apply()
    if Save.Settings then SetMsaaEnabled(Save.Settings.msaa) end
    for key, channel in pairs(Settings.CHANNELS) do SetChannelVolume(channel, Settings[key]) end
end

return Settings
