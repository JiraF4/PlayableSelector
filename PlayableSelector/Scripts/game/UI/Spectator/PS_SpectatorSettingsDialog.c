/**
 * @brief Controls the spectator settings overlay and persists changes immediately.
 */
class PS_SpectatorSettingsDialog : ScriptedWidgetComponent
{
	protected Widget m_wRoot;
	protected SCR_SpinBoxComponent m_hPlayerListPinned;
	protected SCR_SpinBoxComponent m_hShowDeadPlayers;
	protected SCR_SpinBoxComponent m_hVoiceChatPinned;
	protected SCR_SpinBoxComponent m_hShowCharacterIcons;
	protected PS_SpectatorMenu m_SpectatorMenu;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wRoot = w;
		m_wRoot.SetVisible(false);

		m_hPlayerListPinned = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_PlayerListPinned", w);
		m_hShowDeadPlayers = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowDeadPlayers", w);
		m_hVoiceChatPinned = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_VoiceChatPinned", w);
		m_hShowCharacterIcons = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowCharacterIcons", w);

		if (m_hPlayerListPinned)
			m_hPlayerListPinned.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowDeadPlayers)
			m_hShowDeadPlayers.m_OnChanged.Insert(OnSettingChanged);
		if (m_hVoiceChatPinned)
			m_hVoiceChatPinned.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowCharacterIcons)
			m_hShowCharacterIcons.m_OnChanged.Insert(OnSettingChanged);
	}

	override void HandlerDeattached(Widget w)
	{
		if (m_hPlayerListPinned)
			m_hPlayerListPinned.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowDeadPlayers)
			m_hShowDeadPlayers.m_OnChanged.Remove(OnSettingChanged);
		if (m_hVoiceChatPinned)
			m_hVoiceChatPinned.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowCharacterIcons)
			m_hShowCharacterIcons.m_OnChanged.Remove(OnSettingChanged);
		super.HandlerDeattached(w);
	}

	void SetSpectatorMenu(PS_SpectatorMenu menu)
	{
		m_SpectatorMenu = menu;
		UpdateFromSettings();
	}

	void Open()
	{
		if (!m_wRoot)
			return;

		UpdateFromSettings();
		m_wRoot.SetVisible(true);
	}

	void Close()
	{
		if (m_wRoot)
			m_wRoot.SetVisible(false);
	}

	bool IsOpen()
	{
		return m_wRoot && m_wRoot.IsVisible();
	}

	void ResetToDefaults()
	{
		PS_SpectatorSettings.Get().ResetToDefaults();
		UpdateFromSettings();
		if (m_SpectatorMenu)
			m_SpectatorMenu.ApplySpectatorSettings();
	}

	protected void UpdateFromSettings()
	{
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		SetBooleanSpinBox(m_hPlayerListPinned, settings.PlayerListPinned);
		SetBooleanSpinBox(m_hShowDeadPlayers, settings.ShowDeadPlayers);
		SetBooleanSpinBox(m_hVoiceChatPinned, settings.VoiceChatPinned);
		SetBooleanSpinBox(m_hShowCharacterIcons, settings.ShowCharacterIcons);
	}

	protected void SetBooleanSpinBox(SCR_SpinBoxComponent spinBox, bool enabled)
	{
		if (!spinBox)
			return;

		int selectedItem = 0;
		if (enabled)
			selectedItem = 1;
		spinBox.SetCurrentItem(selectedItem, false, false, false);
	}

	protected void OnSettingChanged(SCR_SpinBoxComponent spinBox, int selectedItem)
	{
		if (!spinBox || selectedItem < 0 || selectedItem > 1)
			return;

		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		bool enabled = selectedItem == 1;
		if (spinBox == m_hPlayerListPinned)
			settings.PlayerListPinned = enabled;
		else if (spinBox == m_hShowDeadPlayers)
			settings.ShowDeadPlayers = enabled;
		else if (spinBox == m_hVoiceChatPinned)
			settings.VoiceChatPinned = enabled;
		else if (spinBox == m_hShowCharacterIcons)
			settings.ShowCharacterIcons = enabled;
		else
			return;

		settings.Save();
		if (m_SpectatorMenu)
			m_SpectatorMenu.ApplySpectatorSettings();
	}
}
