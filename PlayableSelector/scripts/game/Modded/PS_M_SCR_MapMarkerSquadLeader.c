modded class SCR_MapMarkerSquadLeader
{
	/**
	 * @issue BUG-83
	 * @cause Condition was inverted (!GetDisableLeaderSquadMarkers) and called super.OnCreateMarker() on a deleted entity.
	 * @solution Delete entity and return early when GetDisableLeaderSquadMarkers() is true; otherwise call super.OnCreateMarker() once.
	 */
	override void OnCreateMarker()
	{
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameModeCoop && gameModeCoop.GetDisableLeaderSquadMarkers())
		{
			SCR_EntityHelper.DeleteEntityAndChildren(this);
			return;
		}
		super.OnCreateMarker();
	}
}