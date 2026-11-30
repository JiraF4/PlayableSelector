/**
 * @brief Скрывает кнопки «Возрождение» (Respawn) и «Заново» (Restart) в меню паузы при активном режиме PS_GameModeCoop.
 * @note С Arma 1.7 ванильный PauseMenuUI не скрывает Respawn при SCR_RespawnSystemComponent.GetInstance() == null,
 *       а Restart отображается при запуске без репликации (в Workbench / локально).
 */
modded class PauseMenuUI
{
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		if (!GetGame() || !PS_GameModeCoop.Cast(GetGame().GetGameMode()))
			return;

		PS_HideMenuButton("Respawn");
		PS_HideMenuButton("Restart");
	}

	protected void PS_HideMenuButton(string widgetName)
	{
		if (!m_wRoot)
			return;

		SCR_ButtonTextComponent comp = SCR_ButtonTextComponent.GetButtonText(widgetName, m_wRoot);
		if (!comp)
			return;

		Widget rootWidget = comp.GetRootWidget();
		if (rootWidget)
			rootWidget.SetVisible(false);
	}
}
