[BaseContainerProps(), SCR_BaseManualCameraComponentTitle()]
modded class SCR_AdjustSpeedManualCameraComponent
{
	void ResetSpeed()
	{
		m_fMultiplier = 1.0;
		m_OnSpeedChange.Invoke(m_fMultiplier, true);
		UpdateWidget();
	}
}
