//! @brief Forwards protected SCR_PersistenceSystem.OnAfterLoad result to PS_GameModeCoop on the server.
modded class SCR_PersistenceSystem
{
	override protected void OnAfterLoad(bool success)
	{
		super.OnAfterLoad(success);

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (gameMode && Replication.IsServer())
			gameMode.OnNativeLoadResult_S(success);
	}
}
