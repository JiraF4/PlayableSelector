//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class PS_FirstPersonSpectateSelectedContextAction : SCR_SelectedEntitiesContextAction
{
	override bool CanBeShown(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		return selectedEntity.GetEntityType() == EEditableEntityType.CHARACTER;
	}
	override bool CanBePerformed(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition, int flags)
	{
		int targetPlayerId = GetTargetPlayerId(selectedEntity);
		if (targetPlayerId < 1)
			return false;

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		if (targetPlayerId == localPlayerId)
			return false;

		return PS_FirstPersonSpectatorComponent.CanWatch(localPlayerId, targetPlayerId);
	}
	override void Perform(SCR_EditableEntityComponent selectedEntity, vector cursorWorldPosition)
	{
		int targetPlayerId = GetTargetPlayerId(selectedEntity);
		if (targetPlayerId < 1)
			return;

		PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
		if (spectatorComp)
			spectatorComp.RequestSpectate(targetPlayerId);
	}

	protected int GetTargetPlayerId(SCR_EditableEntityComponent selectedEntity)
	{
		IEntity owner = selectedEntity.GetOwner();
		if (!owner)
			return -1;

		return GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(owner);
	}
};
