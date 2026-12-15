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
	protected SCR_InputButtonComponent m_hCloseHintButton;
	protected SCR_InputButtonComponent m_hResetHintButton;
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

		Widget closeButton = w.FindAnyWidget("SpectatorSettingsCloseButton");
		if (closeButton)
		{
			m_hCloseHintButton = SCR_InputButtonComponent.Cast(closeButton.FindHandler(SCR_InputButtonComponent));
			if (m_hCloseHintButton)
				m_hCloseHintButton.m_OnClicked.Insert(OnCloseHintClicked);
		}
		Widget resetButton = w.FindAnyWidget("SpectatorSettingsResetButton");
		if (resetButton)
		{
			m_hResetHintButton = SCR_InputButtonComponent.Cast(resetButton.FindHandler(SCR_InputButtonComponent));
			if (m_hResetHintButton)
				m_hResetHintButton.m_OnClicked.Insert(OnResetHintClicked);
		}

		HideSpinBoxDemoLabels();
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
		if (m_hCloseHintButton)
			m_hCloseHintButton.m_OnClicked.Remove(OnCloseHintClicked);
		if (m_hResetHintButton)
			m_hResetHintButton.m_OnClicked.Remove(OnResetHintClicked);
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

	protected void OnCloseHintClicked(SCR_ButtonBaseComponent button)
	{
		Close();
	}

	protected void OnResetHintClicked(SCR_ButtonBaseComponent button)
	{
		ResetToDefaults();
	}

	/**
	 * @brief Hides the static "SpinBox" caption baked into the WLib_SpinBox demo prefab.
	 * @details The component creates the real row label from m_sLabel; the prefab's own
	 *          demo caption stays next to it and has no setting of its own to override.
	 */
	protected void HideSpinBoxDemoLabels()
	{
		if (m_hPlayerListPinned)
			HideDemoLabel(m_hPlayerListPinned.GetRootWidget());
		if (m_hShowDeadPlayers)
			HideDemoLabel(m_hShowDeadPlayers.GetRootWidget());
		if (m_hVoiceChatPinned)
			HideDemoLabel(m_hVoiceChatPinned.GetRootWidget());
		if (m_hShowCharacterIcons)
			HideDemoLabel(m_hShowCharacterIcons.GetRootWidget());
	}

	protected void HideDemoLabel(Widget root)
	{
		if (!root)
			return;

		Widget child = root.GetChildren();
		while (child)
		{
			TextWidget text = TextWidget.Cast(child);
			if (text && text.GetText() == "SpinBox")
				text.SetVisible(false);

			HideDemoLabel(child);
			child = child.GetSibling();
		}
	}
}
