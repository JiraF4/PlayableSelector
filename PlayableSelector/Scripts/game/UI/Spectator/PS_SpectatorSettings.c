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

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowVehicleIcons = true;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowVehicleNames = true;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowMapIcons = true;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowMapPlayerNames = true;

	[Attribute("false", UIWidgets.CheckBox)]
	bool KillListPinned;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowVoNOverlay = true;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowGameTimer = true;

	// 0 = show bar (no numbers, legacy look), 1 = hidden
	[Attribute("0")]
	int SidesRatioMode;

	// 0 = hidden, 1 = compact (name/callsign + vitals only), 2 = extended (all GM-style details)
	[Attribute("2")]
	int StatusTooltipMode = 2;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowStatusTooltipBio = true;

	// 0 = hidden, 1 = compact (name + armor/fuel bars), 2 = extended (supplies + compartments)
	[Attribute("2")]
	int VehicleTooltipMode = 2;

	[Attribute("true", UIWidgets.CheckBox)]
	bool ShowCameraSpeed = true;

	[Attribute("false", UIWidgets.CheckBox)]
	bool ShowXRay;

	[Attribute("1000")]
	int XRayRange = 1000;
	
	bool IsDefault()
	{
		if (PlayerListPinned || !ShowDeadPlayers || VoiceChatPinned)
			return false;
		if (!ShowCharacterIcons || !ShowVehicleIcons || !ShowVehicleNames)
			return false;
		if (!ShowMapIcons || !ShowMapPlayerNames || KillListPinned)
			return false;
		if (!ShowVoNOverlay || !ShowGameTimer || SidesRatioMode != 0)
			return false;
		if (StatusTooltipMode != 2 || !ShowStatusTooltipBio || VehicleTooltipMode != 2)
			return false;
		if (!ShowCameraSpeed || ShowXRay || XRayRange != 1000)
			return false;
		return true;
	}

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
		ShowVehicleIcons = true;
		ShowVehicleNames = true;
		ShowMapIcons = true;
		ShowMapPlayerNames = true;
		KillListPinned = false;
		ShowVoNOverlay = true;
		ShowGameTimer = true;
		SidesRatioMode = 0;
		StatusTooltipMode = 2;
		ShowStatusTooltipBio = true;
		VehicleTooltipMode = 2;
		ShowCameraSpeed = true;
		ShowXRay = false;
		XRayRange = 1000;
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
