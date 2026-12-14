[BaseContainerProps()]
class PS_SpectatorFirstPersonLockEditorAttribute : SCR_BaseEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!IsGameMode(item))
			return null;

		PS_GameModeCoop coopMode = PS_GameModeCoop.Cast(item);
		if (!coopMode)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(coopMode.GetSpectatorFirstPersonLock());
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		PS_GameModeCoop coopMode = PS_GameModeCoop.Cast(item);
		if (!coopMode)
			return;

		coopMode.SetSpectatorFirstPersonLock(var.GetBool(), playerID);
	}
}
