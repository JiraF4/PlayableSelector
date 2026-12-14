[EntityEditorProps(category: "GameScripted/Camera", description: "Manual camera", color: "0 255 255 255")]
class PS_ManualCameraSpectatorClass : SCR_ManualCameraClass
{
}

class PS_ManualCameraSpectator : SCR_ManualCamera
{
	// while set, the camera stops steering itself and mirrors the spectated player instead
	protected PS_FirstPersonSpectatorView m_FirstPersonProvider;
	protected float m_fDefaultNearPlane;
	protected float m_fDefaultFov;

	// the body's pose for this frame, evaluated in FRAME and placed in POSTFRAME
	protected bool m_bFirstPersonPoseEvaluated;
	protected vector m_aFirstPersonTransform[4];
	protected float m_fFirstPersonFov;

	bool IsFirstPersonActive()
	{
		return m_FirstPersonProvider != null;
	}

	//@workaround SetVerticalFOV and SetNearPlane are written every frame because a player camera and a free
	// camera disagree about both; whatever else moves the camera (an idle manual component) is
	// suppressed while a provider is set, otherwise it wins the frame.
	void SetFirstPersonProvider(PS_FirstPersonSpectatorView provider)
	{
		m_FirstPersonProvider = provider;

		if (provider)
		{
			SetEventMask(EntityEvent.FRAME);
			m_fDefaultNearPlane = GetNearPlane();
			m_fDefaultFov = GetVerticalFOV();
			SetInputEnabled(false);
			Detach();
			return;
		}

		ClearEventMask(EntityEvent.FRAME);
		m_bFirstPersonPoseEvaluated = false;

		if (m_fDefaultNearPlane > 0)
			SetNearPlane(m_fDefaultNearPlane);

		m_fDefaultNearPlane = 0;

		// the view we drove was a scope; a free camera that keeps its FOV resumes already zoomed through it
		if (m_fDefaultFov > 0)
			SetVerticalFOV(m_fDefaultFov);

		m_fDefaultFov = 0;

		// the body is about to go away, so the camera may not stay attached to it
		if (GetParent())
			GetParent().RemoveChild(this, true);
	}

	override protected void EOnPostFrame(IEntity owner, float timeSlice)
	{
		if (m_FirstPersonProvider)
			UpdateFirstPersonCamera(timeSlice);

		super.EOnPostFrame(owner, timeSlice);
	}

	/*
		Evaluated in FRAME, placed in POSTFRAME. Only the body's pose survives from FRAME: it rides on the
		vehicle in local matrices. The camera stream is placed against the real character, which reaches its
		final place later in the frame - read now, the camera would trail the vehicle by a frame.
	*/
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		m_bFirstPersonPoseEvaluated = false;

		if (!m_FirstPersonProvider)
			return;

		m_FirstPersonProvider.EvaluateCamera(timeSlice, m_aFirstPersonTransform, m_fFirstPersonFov);
		m_bFirstPersonPoseEvaluated = m_FirstPersonProvider.IsBodyShown();
	}

	protected void UpdateFirstPersonCamera(float timeSlice)
	{
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager || cameraManager.CurrentCamera() != this)
			return;

		vector transform[4];
		float fov;
		bool isValid;

		if (m_bFirstPersonPoseEvaluated)
		{
			isValid = true;
			Math3D.MatrixCopy(m_aFirstPersonTransform, transform);
			fov = m_fFirstPersonFov;
			m_bFirstPersonPoseEvaluated = false;
		}
		else
		{
			isValid = m_FirstPersonProvider.EvaluateCamera(timeSlice, transform, fov);
		}

		if (isValid)
		{
			vector local[4];
			PlaceFirstPersonCamera(m_FirstPersonProvider.GetCameraParent(local), transform, local);
			SetVerticalFOV(fov);

			// a player aims through a camera that clips far closer than a free one, or the weapon is cut off
			float nearPlane = m_FirstPersonProvider.GetCameraNearPlane();
			if (nearPlane <= 0)
				nearPlane = m_fDefaultNearPlane;

			if (nearPlane > 0)
				SetNearPlane(nearPlane);
		}

		ApplyTransform(timeSlice);
		m_FirstPersonProvider.OnCameraPostFrame(timeSlice);
	}

	/*
		On the body the camera is a child of the part it looks along, so the engine resolves both in one
		hierarchy and draws them from the same evaluation. Otherwise it is placed in world space.
	*/
	protected void PlaceFirstPersonCamera(IEntity parent, vector world[4], vector local[4])
	{
		IEntity currentParent = GetParent();
		if (parent)
		{
			if (currentParent != parent)
			{
				if (currentParent)
					currentParent.RemoveChild(this, false);

				parent.AddChild(this, -1, EAddChildFlags.AUTO_TRANSFORM);
			}

			SetLocalTransform(local);
			return;
		}

		if (currentParent)
			currentParent.RemoveChild(this, true);

		SetTransform(world);
	}

	// while mirroring a player nothing else may move the camera - an idle component still writes the transform
	override protected void ProcessComponents(float timeSlice = 0)
	{
		if (m_FirstPersonProvider)
			return;

		super.ProcessComponents(timeSlice);
	}

	// Place the camera 5 meters behind and 2 meters above a target position, oriented to look at it.
	// Used when a player dies: the spectator starts behind their own corpse.
	static const float SPECTATE_BEHIND_DISTANCE = 5.0;
	static const float SPECTATE_ABOVE_OFFSET = 2.0;
	void SetCameraBehindPosition(vector targetPos, vector targetForward)
	{
		vector backDir = -targetForward;
		backDir[1] = 0;
		// Ragdoll guard: if the corpse tumbled and its forward is near-vertical, the horizontal
		// component collapses to zero — fall back to a default "behind" direction.
		if (backDir.Length() < 0.01)
			backDir = vector.Forward;
		backDir = backDir.Normalized();

		vector cameraPos = targetPos + backDir * SPECTATE_BEHIND_DISTANCE + vector.Up * SPECTATE_ABOVE_OFFSET;

		// Terrain protection: clamp to surface Y so the camera never ends up underground
		float surfaceY = GetGame().GetWorld().GetSurfaceY(cameraPos[0], cameraPos[2]);
		if (cameraPos[1] < surfaceY + 1.0)
			cameraPos[1] = surfaceY + 1.0;

		// Build a transform that looks from cameraPos toward the target
		vector dir = targetPos - cameraPos;
		vector angles = dir.VectorToAngles();
		angles[2] = 0; // no roll
		vector mat[4];
		Math3D.AnglesToMatrix(angles, mat);
		mat[3] = cameraPos;

		SetTransform(mat);
	}

}
