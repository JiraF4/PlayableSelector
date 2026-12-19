/**
 * @brief Controls the spectator settings overlay and persists changes immediately.
 */
class PS_SpectatorSettingsDialog : ScriptedWidgetComponent
{
	protected static const int XRAY_RANGE_MIN = 100;
	protected static const int XRAY_RANGE_STEP = 100;
	protected static const int XRAY_RANGE_MAX = 2000;
	protected static const int XRAY_RANGE_DEFAULT = 1000;

	protected Widget m_wRoot;
	protected SCR_SpinBoxComponent m_hPlayerListPinned;
	protected SCR_SpinBoxComponent m_hShowDeadPlayers;
	protected SCR_SpinBoxComponent m_hVoiceChatPinned;
	protected SCR_SpinBoxComponent m_hShowCharacterIcons;
	protected SCR_SpinBoxComponent m_hShowVehicleIcons;
	protected SCR_SpinBoxComponent m_hShowVehicleNames;
	protected SCR_SpinBoxComponent m_hShowMapIcons;
	protected SCR_SpinBoxComponent m_hShowMapPlayerNames;
	protected SCR_SpinBoxComponent m_hKillListPinned;
	protected SCR_SpinBoxComponent m_hShowVoNOverlay;
	protected SCR_SpinBoxComponent m_hShowGameTimer;
	protected SCR_SpinBoxComponent m_hSidesRatio;
	protected SCR_SpinBoxComponent m_hShowStatusTooltip;
	protected SCR_SpinBoxComponent m_hShowStatusTooltipBio;
	protected SCR_SpinBoxComponent m_hShowVehicleTooltip;
	protected SCR_SpinBoxComponent m_hShowXRay;
	protected SCR_SliderComponent m_hXRayRange;
	protected SCR_SpinBoxComponent m_hShowCameraSpeed;
	protected SCR_InputButtonComponent m_hCloseHintButton;
	protected SCR_InputButtonComponent m_hResetHintButton;
	protected PS_SpectatorMenu m_SpectatorMenu;
	protected Widget m_wFocusBeforeOpen;
	protected bool m_bResetLit;
	protected bool m_bResetStateApplied;
	protected bool m_bUpdatingXRayRange;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wRoot = w;
		m_wRoot.SetVisible(false);

		m_hPlayerListPinned = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_PlayerListPinned", w);
		m_hShowDeadPlayers = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowDeadPlayers", w);
		m_hVoiceChatPinned = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_VoiceChatPinned", w);
		m_hShowCharacterIcons = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowCharacterIcons", w);
		m_hShowVehicleIcons = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowVehicleIcons", w);
		m_hShowVehicleNames = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowVehicleNames", w);
		m_hShowMapIcons = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowMapIcons", w);
		m_hShowMapPlayerNames = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowMapPlayerNames", w);
		m_hKillListPinned = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_KillListPinned", w);
		m_hShowVoNOverlay = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowVoNOverlay", w);
		m_hShowGameTimer = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowGameTimer", w);
		m_hSidesRatio = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_SidesRatio", w);
		m_hShowStatusTooltip = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowStatusTooltip", w);
		m_hShowStatusTooltipBio = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowStatusTooltipBio", w);
		m_hShowVehicleTooltip = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowVehicleTooltip", w);
		m_hShowXRay = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowXRay", w);
		m_hXRayRange = SCR_SliderComponent.GetSliderComponent("PS_XRayRange", w);
		m_hShowCameraSpeed = SCR_SpinBoxComponent.GetSpinBoxComponent("PS_ShowCameraSpeed", w);

		if (m_hPlayerListPinned)
			m_hPlayerListPinned.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowDeadPlayers)
			m_hShowDeadPlayers.m_OnChanged.Insert(OnSettingChanged);
		if (m_hVoiceChatPinned)
			m_hVoiceChatPinned.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowCharacterIcons)
			m_hShowCharacterIcons.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowVehicleIcons)
			m_hShowVehicleIcons.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowVehicleNames)
			m_hShowVehicleNames.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowMapIcons)
			m_hShowMapIcons.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowMapPlayerNames)
			m_hShowMapPlayerNames.m_OnChanged.Insert(OnSettingChanged);
		if (m_hKillListPinned)
			m_hKillListPinned.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowVoNOverlay)
			m_hShowVoNOverlay.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowGameTimer)
			m_hShowGameTimer.m_OnChanged.Insert(OnSettingChanged);
		if (m_hSidesRatio)
			m_hSidesRatio.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowStatusTooltip)
			m_hShowStatusTooltip.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowStatusTooltipBio)
			m_hShowStatusTooltipBio.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowVehicleTooltip)
			m_hShowVehicleTooltip.m_OnChanged.Insert(OnSettingChanged);
		if (m_hShowXRay)
			m_hShowXRay.m_OnChanged.Insert(OnSettingChanged);
		if (m_hXRayRange)
		{
			m_hXRayRange.m_OnChanged.Insert(OnXRayRangeChanged);
			m_hXRayRange.GetOnChangedFinal().Insert(OnXRayRangeChangedFinal);
		}
		if (m_hShowCameraSpeed)
			m_hShowCameraSpeed.m_OnChanged.Insert(OnSettingChanged);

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
		if (m_hShowVehicleIcons)
			m_hShowVehicleIcons.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowVehicleNames)
			m_hShowVehicleNames.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowMapIcons)
			m_hShowMapIcons.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowMapPlayerNames)
			m_hShowMapPlayerNames.m_OnChanged.Remove(OnSettingChanged);
		if (m_hKillListPinned)
			m_hKillListPinned.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowVoNOverlay)
			m_hShowVoNOverlay.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowGameTimer)
			m_hShowGameTimer.m_OnChanged.Remove(OnSettingChanged);
		if (m_hSidesRatio)
			m_hSidesRatio.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowStatusTooltip)
			m_hShowStatusTooltip.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowStatusTooltipBio)
			m_hShowStatusTooltipBio.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowVehicleTooltip)
			m_hShowVehicleTooltip.m_OnChanged.Remove(OnSettingChanged);
		if (m_hShowXRay)
			m_hShowXRay.m_OnChanged.Remove(OnSettingChanged);
		if (m_hXRayRange)
		{
			m_hXRayRange.m_OnChanged.Remove(OnXRayRangeChanged);
			m_hXRayRange.GetOnChangedFinal().Remove(OnXRayRangeChangedFinal);
		}
		if (m_hShowCameraSpeed)
			m_hShowCameraSpeed.m_OnChanged.Remove(OnSettingChanged);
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

		bool wasOpen = IsOpen();
		UpdateFromSettings();
		if (m_SpectatorMenu)
			m_SpectatorMenu.ApplySpectatorSettings();
		HideSpinBoxDemoLabels();
		m_wRoot.SetVisible(true);

		// Focus must land on the overlay itself, not stay on the HUD button behind it
		if (!wasOpen)
			m_wFocusBeforeOpen = GetGame().GetWorkspace().GetFocusedWidget();
		FocusFirstSpinBox();
		GetGame().GetCallqueue().CallLater(FocusFirstSpinBox, 0);
		if (m_SpectatorMenu)
			m_SpectatorMenu.OnSpectatorSettingsDialogOpened();
	}

	void Close()
	{
		if (!m_wRoot)
			return;

		// Persist the slider value even if its change-final event never fired
		// (e.g. value changed only via keyboard steps), without overwriting on menu teardown when closed.
		if (IsOpen())
			PS_SpectatorSettings.Get().Save();
		m_wRoot.SetVisible(false);
		if (m_SpectatorMenu)
			m_SpectatorMenu.OnSpectatorSettingsDialogClosed();
		RestoreFocusBeforeOpen();
	}

	protected void FocusFirstSpinBox()
	{
		if (!IsOpen() || !m_hPlayerListPinned)
			return;

		Widget w = m_hPlayerListPinned.GetRootWidget();
		if (w)
			GetGame().GetWorkspace().SetFocusedWidget(w);
	}

	protected void RestoreFocusBeforeOpen()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		Widget focused = workspace.GetFocusedWidget();
		if (focused && SCR_WidgetTools.InHierarchy(focused, m_wRoot))
		{
			if (m_wFocusBeforeOpen && m_wFocusBeforeOpen.IsVisible())
				workspace.SetFocusedWidget(m_wFocusBeforeOpen);
			else
				workspace.SetFocusedWidget(null);
		}
		m_wFocusBeforeOpen = null;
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

	/**
	 * @brief Pushes persisted settings into the spinboxes without firing change callbacks.
	 */
	void UpdateFromSettings()
	{
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		SetBooleanSpinBox(m_hPlayerListPinned, settings.PlayerListPinned);
		SetBooleanSpinBox(m_hShowDeadPlayers, settings.ShowDeadPlayers);
		SetBooleanSpinBox(m_hVoiceChatPinned, settings.VoiceChatPinned);
		SetBooleanSpinBox(m_hShowCharacterIcons, settings.ShowCharacterIcons);
		SetBooleanSpinBox(m_hShowVehicleIcons, settings.ShowVehicleIcons);
		SetBooleanSpinBox(m_hShowVehicleNames, settings.ShowVehicleNames);
		SetBooleanSpinBox(m_hShowMapIcons, settings.ShowMapIcons);
		SetBooleanSpinBox(m_hShowMapPlayerNames, settings.ShowMapPlayerNames);
		SetBooleanSpinBox(m_hKillListPinned, settings.KillListPinned);
		SetBooleanSpinBox(m_hShowVoNOverlay, settings.ShowVoNOverlay);
		SetBooleanSpinBox(m_hShowGameTimer, settings.ShowGameTimer);
		SetIndexSpinBox(m_hSidesRatio, settings.SidesRatioMode, 1);
		SetIndexSpinBox(m_hShowStatusTooltip, settings.StatusTooltipMode, 2);
		SetBooleanSpinBox(m_hShowStatusTooltipBio, settings.ShowStatusTooltipBio);
		SetIndexSpinBox(m_hShowVehicleTooltip, settings.VehicleTooltipMode, 2);
		SetBooleanSpinBox(m_hShowXRay, settings.ShowXRay);
		int xrayRange = settings.XRayRange;
		if (xrayRange < XRAY_RANGE_MIN || xrayRange > XRAY_RANGE_MAX)
			xrayRange = XRAY_RANGE_DEFAULT;
		if (m_hXRayRange)
		{
			// SetValue fires m_OnChanged; the guard keeps the programmatic
			// sync from re-saving the value it is about to display.
			m_bUpdatingXRayRange = true;
			m_hXRayRange.SetValue(xrayRange, false);
			m_bUpdatingXRayRange = false;
		}
		SetBooleanSpinBox(m_hShowCameraSpeed, settings.ShowCameraSpeed);
		UpdateResetButtonState();
	}

	// The reset hint is lit orange (same as the ESC keycap) only while some setting
	// differs from its default; at defaults it stays dim grey and does nothing.
	protected void UpdateResetButtonState()
	{
		if (!m_hResetHintButton)
			return;

		bool lit = !PS_SpectatorSettings.Get().IsDefault();
		if (m_bResetStateApplied && lit == m_bResetLit)
			return;
		m_bResetLit = lit;
		m_bResetStateApplied = true;

		if (lit)
		{
			m_hResetHintButton.m_ActionDefault = Color.FromSRGBA(226, 167, 79, 255);
			m_hResetHintButton.m_ActionHovered = Color.FromSRGBA(255, 201, 110, 255);
		}
		else
		{
			m_hResetHintButton.m_ActionDefault = Color.FromSRGBA(107, 107, 110, 255);
			m_hResetHintButton.m_ActionHovered = Color.FromSRGBA(133, 133, 135, 255);
		}
		m_hResetHintButton.GetOnUpdateEnableColor().Invoke();

		if (!lit)
			m_hResetHintButton.SetLabelColor(Color.FromSRGBA(140, 140, 140, 255));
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

	protected void SetIndexSpinBox(SCR_SpinBoxComponent spinBox, int index, int maxIndex)
	{
		if (!spinBox)
			return;

		if (index < 0 || index > maxIndex)
			index = 0;
		spinBox.SetCurrentItem(index, false, false, false);
	}

	protected void OnSettingChanged(SCR_SpinBoxComponent spinBox, int selectedItem)
	{
		if (!spinBox)
			return;

		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		if (spinBox == m_hSidesRatio)
		{
			if (selectedItem < 0 || selectedItem > 1)
				return;
			settings.SidesRatioMode = selectedItem;
		}
		else if (spinBox == m_hShowStatusTooltip)
		{
			if (selectedItem < 0 || selectedItem > 2)
				return;
			settings.StatusTooltipMode = selectedItem;
		}
		else if (spinBox == m_hShowVehicleTooltip)
		{
			if (selectedItem < 0 || selectedItem > 2)
				return;
			settings.VehicleTooltipMode = selectedItem;
		}
		else
		{
			if (selectedItem < 0 || selectedItem > 1)
				return;

			bool enabled = selectedItem == 1;
			if (spinBox == m_hPlayerListPinned)
				settings.PlayerListPinned = enabled;
			else if (spinBox == m_hShowDeadPlayers)
				settings.ShowDeadPlayers = enabled;
			else if (spinBox == m_hVoiceChatPinned)
				settings.VoiceChatPinned = enabled;
			else if (spinBox == m_hShowCharacterIcons)
				settings.ShowCharacterIcons = enabled;
			else if (spinBox == m_hShowVehicleIcons)
				settings.ShowVehicleIcons = enabled;
			else if (spinBox == m_hShowVehicleNames)
				settings.ShowVehicleNames = enabled;
			else if (spinBox == m_hShowMapIcons)
				settings.ShowMapIcons = enabled;
			else if (spinBox == m_hShowMapPlayerNames)
				settings.ShowMapPlayerNames = enabled;
			else if (spinBox == m_hKillListPinned)
				settings.KillListPinned = enabled;
			else if (spinBox == m_hShowVoNOverlay)
				settings.ShowVoNOverlay = enabled;
			else if (spinBox == m_hShowGameTimer)
				settings.ShowGameTimer = enabled;
			else if (spinBox == m_hShowStatusTooltipBio)
				settings.ShowStatusTooltipBio = enabled;
			else if (spinBox == m_hShowXRay)
				settings.ShowXRay = enabled;
			else if (spinBox == m_hShowCameraSpeed)
				settings.ShowCameraSpeed = enabled;
			else
				return;
		}

		settings.Save();
		UpdateResetButtonState();
		if (m_SpectatorMenu)
			m_SpectatorMenu.ApplySpectatorSettings();
	}

	protected void OnXRayRangeChanged(SCR_SliderComponent slider, float value)
	{
		if (!slider || m_bUpdatingXRayRange)
			return;

		int range = Math.Round(value);
		if (range < XRAY_RANGE_MIN)
			range = XRAY_RANGE_MIN;
		if (range > XRAY_RANGE_MAX)
			range = XRAY_RANGE_MAX;

		// Quantize to the slider step grid (100 m) in case of float drift.
		range = XRAY_RANGE_MIN + ((range - XRAY_RANGE_MIN) / XRAY_RANGE_STEP) * XRAY_RANGE_STEP;

		// Live-apply only: a slider drag fires this continuously, so the
		// profile write is deferred to OnXRayRangeChangedFinal / Close.
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		settings.XRayRange = range;
		UpdateResetButtonState();
		if (m_SpectatorMenu)
			m_SpectatorMenu.ApplySpectatorSettings();
	}

	protected void OnXRayRangeChangedFinal(SCR_SliderComponent slider, float value)
	{
		if (!slider || m_bUpdatingXRayRange)
			return;

		PS_SpectatorSettings.Get().Save();
	}

	protected void OnCloseHintClicked(SCR_ButtonBaseComponent button)
	{
		Close();
	}

	protected void OnResetHintClicked(SCR_ButtonBaseComponent button)
	{
		if (PS_SpectatorSettings.Get().IsDefault())
			return;

		ResetToDefaults();
	}

	/**
	 * @brief Hides the spinbox-owned row captions; left-aligned labels in the layout replace them.
	 * @details WLib_SpinBox bakes in a static "SpinBox" demo caption and its created label text is
	 *          center-aligned, while the design wants setting names on the left. The created label
	 *          widget stays in the row layout (positions of arrows/value unchanged), only its text
	 *          is hidden; the overlay labels drawn in SpectatorMenu.layout show the same strings.
	 */
	protected void HideSpinBoxDemoLabels()
	{
		HideSpinBoxLabel(m_hPlayerListPinned, "#PS_SpectatorSettings_DisplayMode");
		HideSpinBoxLabel(m_hShowDeadPlayers, "#PS_SpectatorSettings_ShowDeadPlayers");
		HideSpinBoxLabel(m_hVoiceChatPinned, "#PS_SpectatorSettings_DisplayMode");
		HideSpinBoxLabel(m_hShowCharacterIcons, "#PS_SpectatorSettings_ShowCharacterIcons");
		HideSpinBoxLabel(m_hShowVehicleIcons, "#PS_SpectatorSettings_ShowVehicleIcons");
		HideSpinBoxLabel(m_hShowVehicleNames, "#PS_SpectatorSettings_ShowVehicleNames");
		HideSpinBoxLabel(m_hShowMapIcons, "#PS_SpectatorSettings_ShowMapIcons");
		HideSpinBoxLabel(m_hShowMapPlayerNames, "#PS_SpectatorSettings_ShowMapPlayerNames");
		HideSpinBoxLabel(m_hKillListPinned, "#PS_SpectatorSettings_DisplayMode");
		HideSpinBoxLabel(m_hShowVoNOverlay, "#PS_SpectatorSettings_ShowVoNOverlay");
		HideSpinBoxLabel(m_hShowGameTimer, "#PS_SpectatorSettings_ShowGameTimer");
		HideSpinBoxLabel(m_hSidesRatio, "#PS_SpectatorSettings_SidesRatio");
		HideSpinBoxLabel(m_hShowStatusTooltip, "#PS_SpectatorSettings_ShowStatusTooltip");
		HideSpinBoxLabel(m_hShowStatusTooltipBio, "#PS_SpectatorSettings_ShowStatusTooltipBio");
		HideSpinBoxLabel(m_hShowVehicleTooltip, "#PS_SpectatorSettings_ShowVehicleTooltip");
		HideSpinBoxLabel(m_hShowXRay, "#PS_SpectatorSettings_ShowXRay");
		HideSpinBoxLabel(m_hXRayRange, "#PS_SpectatorSettings_XRayRange");
		HideSpinBoxLabel(m_hShowCameraSpeed, "#PS_SpectatorSettings_ShowCameraSpeed");
	}

	protected void HideSpinBoxLabel(SCR_ChangeableComponentBase spinBox, string labelKey)
	{
		if (!spinBox)
			return;

		HideLabelText(spinBox.GetRootWidget(), WidgetManager.Translate(labelKey), labelKey);
	}

	protected void HideLabelText(Widget root, string translatedLabel, string labelKey)
	{
		if (!root)
			return;

		Widget child = root.GetChildren();
		while (child)
		{
			TextWidget text = TextWidget.Cast(child);
			if (text)
			{
				string current = text.GetText();
				if (current == "SpinBox" || current == "Slider" || current == translatedLabel || current == labelKey)
					text.SetVisible(false);
			}

			HideLabelText(child, translatedLabel, labelKey);
			child = child.GetSibling();
		}
	}
}
