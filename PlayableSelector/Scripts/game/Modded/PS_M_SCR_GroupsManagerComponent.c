/**
 * @brief Связывает доступность ванильного меню групп (в том числе в PauseMenuUI) с флагом m_bDisableVanillaGroupMenu в PS_GameModeCoop.
 */
modded class SCR_GroupsManagerComponent
{
	override bool IsGroupMenuAllowed()
	{
		if (GetGame())
		{
			PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
			if (gameMode && gameMode.GetDisableVanillaGroupMenu())
				return false;
		}

		return super.IsGroupMenuAllowed();
	}
}
