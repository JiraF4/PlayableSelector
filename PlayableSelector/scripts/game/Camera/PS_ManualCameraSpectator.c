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

	// the fallback view: no stream, the free camera is pinned to the target's own head bone
	protected IEntity m_LockEntity;
	protected vector m_aLockPrevTransform[4];

	bool IsFirstPersonActive()
	{
		return m_FirstPersonProvider != null;
	}

	bool IsLockActive()
	{
		return m_LockEntity != null;
	}

	IEntity GetLockEntity()
	{
		return m_LockEntity;
	}

	//@workaround SetVerticalFOV and SetNearPlane are written every frame because a player camera and a free
	// camera disagree about both; whatever else moves the camera (an idle manual component) is
	// suppressed while a provider is set, otherwise it wins the frame.
	void SetFirstPersonProvider(PS_FirstPersonSpectatorView provider)
	{
		m_FirstPersonProvider = provider;

		if (provider)
		{
			// a stream owns the camera outright, so a fallback lock cannot stay armed underneath it
			ClearLockEntity();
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

		// after super: the frame's manual input is applied by then, so moving away reads as a move away
		if (m_LockEntity)
			UpdateLock();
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

	/*
		The first person a spectator had before the stream existed, kept as the fallback for missions that
		switch the stream off: the camera is set on the target's left eye every frame and turned with their
		head. Nothing is replicated, so a target outside this client's bubble simply is not there - which is
		why a far row is flown to first and locked on the next click.
	*/
	// the camera's own inertia drifts it by centimetres every frame, so leaving is measured, not compared
	static const float LOCK_RELEASE_DISTANCE = 0.5;

	void SetLockEntity(IEntity characterEntity)
	{
		ClearLockEntity();

		m_LockEntity = characterEntity;
		GetTransform(m_aLockPrevTransform);
		UpdateLock();
	}

	protected void ClearLockEntity()
	{
		if (!m_LockEntity)
			return;

		// the alphatest is what lets a camera standing inside a body see out of it
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_LockEntity);
		if (character)
		{
			SCR_CharacterCameraHandlerComponent handler = SCR_CharacterCameraHandlerComponent.Cast(character.FindComponent(SCR_CharacterCameraHandlerComponent));
			if (handler)
				handler.OnAlphatestChange(0);
		}

		m_LockEntity = null;
	}

	protected void UpdateLock()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_LockEntity);
		if (!character)
		{
			ClearLockEntity();
			return;
		}

		// flying away is the way out of a lock, so a real move ends it and the frame to frame drift does not
		vector current[4];
		GetTransform(current);
		if ((current[3] - m_aLockPrevTransform[3]).Length() > LOCK_RELEASE_DISTANCE)
		{
			ClearLockEntity();
			return;
		}

		SCR_CharacterCameraHandlerComponent handler = SCR_CharacterCameraHandlerComponent.Cast(character.FindComponent(SCR_CharacterCameraHandlerComponent));
		if (handler)
			handler.OnAlphatestChange(255);

		Animation anim = m_LockEntity.GetAnimation();
		if (!anim)
			return;

		int boneHead = anim.GetBoneIndex("Head");
		int boneEyeLeft = anim.GetBoneIndex("leftEye");
		if (boneHead < 0 || boneEyeLeft < 0)
			return;

		vector mat[4];
		m_LockEntity.GetTransform(mat);

		vector matHead[4];
		anim.GetBoneMatrix(boneHead, matHead);

		vector matEyeLeft[4];
		anim.GetBoneMatrix(boneEyeLeft, matEyeLeft);

		// the eye rides in the head's space, and the camera looks along the axis the eye bone flips
		vector matRes[4];
		Math3D.MatrixMultiply4(mat, matHead, matRes);

		vector matResEye[4];
		Math3D.MatrixMultiply4(mat, matEyeLeft, matResEye);

		vector matScale[3] = { "1 0 0", "0 1 0", "0 0 -1" };
		vector matRes2[4];
		Math3D.MatrixMultiply3(matRes, matScale, matRes2);

		vector angles = Math3D.MatrixToAngles(matRes2);
		angles[2] = 0;
		// an eye is not where a head camera sits, so the pose is tilted back onto the natural line
		angles[1] = angles[1] + 10.0;
		angles[0] = angles[0] - 5.0;

		vector target[4];
		Math3D.AnglesToMatrix(angles, target);
		target[3] = matResEye[3];

		SetTransform(target);
		GetTransform(m_aLockPrevTransform);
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

	void ResetCamera()
	{
		if (IsFirstPersonActive())
			return;

		ClearLockEntity();
		Detach();

		vector mat[4];
		GetTransform(mat);
		vector pos = mat[3];
		vector angles = Math3D.MatrixToAngles(mat);
		angles[1] = 0;
		angles[2] = 0;
		Math3D.AnglesToMatrix(angles, mat);
		mat[3] = pos;
		SetTransform(mat);

		ResetComponents();

		SCR_AdjustSpeedManualCameraComponent speedComp = SCR_AdjustSpeedManualCameraComponent.Cast(FindCameraComponent(SCR_AdjustSpeedManualCameraComponent));
		if (speedComp)
			speedComp.ResetSpeed();
	}

	void ~PS_ManualCameraSpectator()
	{
		ClearLockEntity();
	}
}
