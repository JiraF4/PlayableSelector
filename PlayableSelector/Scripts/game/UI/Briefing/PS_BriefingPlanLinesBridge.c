/**
 * @brief Client-side extension contract for reading, locally previewing, and publishing PodvalMapLines routes.
 * @note Decouples PlayableSelector from PodvalMapLines: when no bridge is registered, line operations are no-ops.
 */
class PS_BriefingPlanLinesBridge
{
	protected static ref PS_BriefingPlanLinesBridge s_Instance;

	static void Register(PS_BriefingPlanLinesBridge instance)
	{
		s_Instance = instance;
	}

	static PS_BriefingPlanLinesBridge Get()
	{
		return s_Instance;
	}

	void CollectOwnLines(out notnull array<ref PS_BriefingPlanLineData> outLines)
	{
		outLines.Clear();
	}

	int ApplyLinesLocal(notnull array<ref PS_BriefingPlanLineData> lines)
	{
		return 0;
	}

	void GetServerLimits(out int ownCount, out int maxCount)
	{
		ownCount = 0;
		maxCount = 0;
	}

	bool CanUseFactionVisibility()
	{
		return false;
	}

	bool HasLocalGroup()
	{
		return false;
	}

	//! Returns 0 if sent (or kept local for LOCAL lines), 1 if skipped (no group/invalid), 2 if controller unavailable.
	int SendLineToServer(notnull PS_BriefingPlanLineData line, out bool downgradedToGroup)
	{
		downgradedToGroup = false;
		return 2;
	}
}
