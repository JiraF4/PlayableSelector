/**
 * @brief Stores client-only spectator menu preferences in the user profile.
 */
class PS_SpectatorSettings : JsonApiStruct
{
	protected static const string SETTINGS_FILE = "$profile:PS_SpectatorSettings.json";
	protected static const int XRAY_RANGE_MIN = 100;
	protected static const int XRAY_RANGE_MAX = 2000;
	protected static const int XRAY_RANGE_DEFAULT = 1000;

	bool PlayerListPinned;
	bool ShowDeadPlayers = true;
	bool VoiceChatPinned;
	bool ShowCharacterIcons = true;
	bool ShowVehicleIcons = true;
	bool ShowVehicleNames = true;
	bool ShowMapIcons = true;
	bool ShowMapPlayerNames = true;
	bool KillListPinned;
	bool ShowVoNOverlay = true;
	bool ShowGameTimer = true;

	// 0 = show bar (no numbers, legacy look), 1 = hidden
	int SidesRatioMode;

	// 0 = hidden, 1 = compact (name/callsign + vitals only), 2 = extended (all GM-style details)
	int StatusTooltipMode = 2;
	bool ShowStatusTooltipBio = true;

	// 0 = hidden, 1 = compact (name + armor/fuel bars), 2 = extended (supplies + compartments)
	int VehicleTooltipMode = 2;
	bool ShowCameraSpeed = true;
	bool ShowXRay;

	int XRayRange = XRAY_RANGE_DEFAULT;

	void PS_SpectatorSettings()
	{
		RegV("PlayerListPinned");
		RegV("ShowDeadPlayers");
		RegV("VoiceChatPinned");
		RegV("ShowCharacterIcons");
		RegV("ShowVehicleIcons");
		RegV("ShowVehicleNames");
		RegV("ShowMapIcons");
		RegV("ShowMapPlayerNames");
		RegV("KillListPinned");
		RegV("ShowVoNOverlay");
		RegV("ShowGameTimer");
		RegV("SidesRatioMode");
		RegV("StatusTooltipMode");
		RegV("ShowStatusTooltipBio");
		RegV("VehicleTooltipMode");
		RegV("ShowCameraSpeed");
		RegV("ShowXRay");
		RegV("XRayRange");
	}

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
		if (!ShowCameraSpeed || ShowXRay || XRayRange != XRAY_RANGE_DEFAULT)
			return false;
		return true;
	}

	protected static ref PS_SpectatorSettings s_Current;

	static PS_SpectatorSettings Get()
	{
		if (!s_Current)
		{
			s_Current = new PS_SpectatorSettings();
			s_Current.Load();
		}

		return s_Current;
	}

	void Save()
	{
		JsonSaveContext saveContext = new JsonSaveContext();
		saveContext.WriteValue("", this);
		if (!saveContext.SaveToFile(SETTINGS_FILE))
			Print(string.Format("[PS_SpectatorSettings] failed to write %1", SETTINGS_FILE), LogLevel.ERROR);
	}

	protected void Load()
	{
		JsonLoadContext loadContext = new JsonLoadContext();
		if (!loadContext.LoadFromFile(SETTINGS_FILE))
			return;

		if (!loadContext.ReadValue("", this))
		{
			Print(string.Format("[PS_SpectatorSettings] saved file %1 is unreadable, using defaults", SETTINGS_FILE), LogLevel.WARNING);
			return;
		}

		Sanitize();
	}

	protected void Sanitize()
	{
		if (SidesRatioMode < 0 || SidesRatioMode > 1)
			SidesRatioMode = 0;
		if (StatusTooltipMode < 0 || StatusTooltipMode > 2)
			StatusTooltipMode = 2;
		if (VehicleTooltipMode < 0 || VehicleTooltipMode > 2)
			VehicleTooltipMode = 2;
		if (XRayRange < XRAY_RANGE_MIN || XRayRange > XRAY_RANGE_MAX)
			XRayRange = XRAY_RANGE_DEFAULT;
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
		XRayRange = XRAY_RANGE_DEFAULT;
		Save();
	}
}
