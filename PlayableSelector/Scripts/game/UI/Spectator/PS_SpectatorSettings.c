/**
 * @brief Stores client-only spectator menu preferences in the user profile.
 */
class PS_SpectatorSettings : ModuleGameSettings
{
	[Attribute("false", UIWidgets.CheckBox)]
	bool PlayerListPinned;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowDeadPlayers = true;

	[Attribute("false", UIWidgets.CheckBox)]
	bool VoiceChatPinned;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowCharacterIcons = true;

	protected static ref PS_SpectatorSettings s_Current;

	static PS_SpectatorSettings Get()
	{
		if (!s_Current)
		{
			s_Current = new PS_SpectatorSettings();
			BaseContainer settings = GetGame().GetGameUserSettings().GetModule("PS_SpectatorSettings");
			if (settings)
				BaseContainerTools.WriteToInstance(s_Current, settings);

			GetGame().OnUserSettingsChangedInvoker().Insert(s_Current.ReloadFromUserSettings);
		}

		return s_Current;
	}

	void Save()
	{
		BaseContainer settings = GetGame().GetGameUserSettings().GetModule("PS_SpectatorSettings");
		if (!settings)
			return;

		BaseContainerTools.ReadFromInstance(this, settings);
		GetGame().UserSettingsChanged();
	}

	void ResetToDefaults()
	{
		PlayerListPinned = false;
		ShowDeadPlayers = true;
		VoiceChatPinned = false;
		ShowCharacterIcons = true;
		Save();
	}

	protected void ReloadFromUserSettings()
	{
		BaseContainer settings = GetGame().GetGameUserSettings().GetModule("PS_SpectatorSettings");
		if (settings)
			BaseContainerTools.WriteToInstance(this, settings);
	}

	void ~PS_SpectatorSettings()
	{
		if (GetGame())
			GetGame().OnUserSettingsChangedInvoker().Remove(ReloadFromUserSettings);
	}
}
