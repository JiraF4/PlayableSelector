class PS_SpectatorLabelIcon : SCR_ScriptedWidgetComponent
{	
	IEntity m_eEntity;
	
	ImageWidget m_wSpectatorLabelIcon;
	ImageWidget m_wSpectatorLabelIconSelected;
	ButtonWidget m_wLabelButton;
	OverlayWidget m_wSpectatorLabelBackground;
	RichTextWidget m_wSpectatorLabelText;
	PanelWidget m_wSpectatorLabel;
	
	protected float m_fMaxIconDistance = 800.0;
	protected float m_fMinIconDistance = 10.0;
	[Attribute("64.0")]
	protected float m_fMaxIconSize;
	[Attribute("4.0")]
	protected float m_fMinIconSize;
	protected float m_fMaxIconOpacity = 1;
	protected float m_fMinIconOpacity = 0.8;
	
	protected float m_fMaxLabelDistance = 25.0;
	protected float m_fMinLabelDistance = 10.0;
	
	protected TNodeId w_iBoneIndex;
	
	protected float m_fDistanceToIcon;
	
	protected bool m_bForceShowName;
	protected bool m_bSelected;
	protected vector m_vScreenPos;
	protected bool m_bHasScreenPos;

	protected int m_iLastRootVisible = -1;
	protected float m_fSelectedOpacity;
	protected float m_fLastLabelOpacity = -1.0;
	protected float m_fLastIconSize = -1.0;
	protected float m_fLastRootPosX;
	protected float m_fLastRootPosY;
	protected bool m_bHasRootPos;
	protected float m_fLastLabelPosX;
	protected float m_fLastLabelPosY;
	protected bool m_bHasLabelPos;
	protected int m_iLastZOrder;
	protected bool m_bHasZOrder;
	
	vector m_vWorldPosition;
	vector GetWorldPosition()
	{
		return m_vWorldPosition;
	}
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		
		m_wSpectatorLabelIcon = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIcon"));
		m_wSpectatorLabelIconSelected = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconSelected"));
		m_wLabelButton = ButtonWidget.Cast(w.FindAnyWidget("LabelButton"));
		m_wSpectatorLabelBackground = OverlayWidget.Cast(w.FindAnyWidget("SpectatorLabelBackground"));
		m_wSpectatorLabelText = RichTextWidget.Cast(w.FindAnyWidget("SpectatorLabelText"));
		m_wSpectatorLabel = PanelWidget.Cast(w.FindAnyWidget("SpectatorLabel"));

		if (m_wSpectatorLabelIconSelected)
			m_fSelectedOpacity = m_wSpectatorLabelIconSelected.GetOpacity();
	}

	void SetRootVisible_C(bool visible)
	{
		int vis = 0;
		if (visible)
			vis = 1;
		if (m_iLastRootVisible == vis)
			return;
		m_iLastRootVisible = vis;
		if (m_wRoot)
			m_wRoot.SetVisible(visible);
	}
	
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		m_bForceShowName = true;
		return true;
	}
	
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		m_bForceShowName = false;
		return true;
	}
	
	void SetSelected(bool selected)
	{
		m_bSelected = selected;
	}
	
	void SetEntity(IEntity entity, string boneName)
	{
		m_eEntity = entity;
		w_iBoneIndex = 0;
		m_bHasRootPos = false;
		m_bHasLabelPos = false;
		m_bHasZOrder = false;
		m_fLastIconSize = -1.0;
		m_fLastLabelOpacity = -1.0;
		if (entity && boneName != "")
		{
			// Animated model may be missing right after spawn or during removal; fall back to origin tracking.
			Animation anim = entity.GetAnimation();
			if (anim)
				w_iBoneIndex = anim.GetBoneIndex(boneName);
		}
	}
	
	IEntity GetEntity()
	{
		return m_eEntity;
	}
	
	protected vector GetWorldTrackPosition_C()
	{
		vector worldPos = m_eEntity.GetOrigin();
		if (w_iBoneIndex > 0)
		{
			Animation anim = m_eEntity.GetAnimation();
			if (anim)
			{
				vector mat[4];
				m_eEntity.GetTransform(mat);
				vector boneMat[4];
				anim.GetBoneMatrix(w_iBoneIndex, boneMat);
				vector resMat[4];
				Math3D.MatrixMultiply4(mat, boneMat, resMat);
				worldPos = resMat[3];
			}
		}
		return worldPos;
	}

	void Update()
	{
		if (!m_eEntity || !m_wRoot)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		BaseWorld world = GetGame().GetWorld();
		CameraManager camMgr = GetGame().GetCameraManager();
		if (!ws || !world || !camMgr)
			return;
		CameraBase cam = camMgr.CurrentCamera();
		if (!cam)
			return;

		m_vWorldPosition = GetWorldTrackPosition_C();
		vector screenPosition = ws.ProjWorldToScreen(m_vWorldPosition, world);

		vector cameraPosition = cam.GetOrigin();
		m_fDistanceToIcon = vector.Distance(cameraPosition, m_vWorldPosition);

		if (screenPosition[2] < 0)
		{
			m_bHasScreenPos = false;
			SetRootVisible_C(false);
			return;
		}
		m_vScreenPos = screenPosition;
		m_bHasScreenPos = true;
		if (m_fDistanceToIcon > m_fMaxIconDistance)
		{
			SetRootVisible_C(false);
			return;
		}
		SetRootVisible_C(true);

		float targetLabelOpacity = 0.0;
		if (m_bForceShowName || m_bSelected)
		{
			targetLabelOpacity = 1.0;
		}
		else if (m_fDistanceToIcon <= m_fMaxLabelDistance)
		{
			targetLabelOpacity = 1.0 - ((m_fDistanceToIcon - m_fMinLabelDistance) / (m_fMaxLabelDistance - m_fMinLabelDistance));
			targetLabelOpacity = Math.Clamp(targetLabelOpacity, 0.0, 1.0);
		}

		if (m_wSpectatorLabel && (m_fLastLabelOpacity < 0.0 || (targetLabelOpacity == 0.0 && m_fLastLabelOpacity != 0.0) || (targetLabelOpacity == 1.0 && m_fLastLabelOpacity != 1.0) || Math.AbsFloat(targetLabelOpacity - m_fLastLabelOpacity) >= 0.01))
		{
			m_wSpectatorLabel.SetOpacity(targetLabelOpacity);
			m_fLastLabelOpacity = targetLabelOpacity;
		}

		float distanceScale = 1.0 - ((m_fDistanceToIcon - m_fMinIconDistance) / (m_fMaxIconDistance - m_fMinIconDistance));
		float currentScale = Math.Clamp(distanceScale, 0.0, 1.0);
		float scaledIconSize = m_fMinIconSize + (m_fMaxIconSize - m_fMinIconSize) * currentScale;

		UpdateLabel();

		if (m_wSpectatorLabelIconSelected)
		{
			float delta = world.GetTimeSlice() * 5.0;
			float nextSelectOpacity = m_fSelectedOpacity;
			if (m_bSelected && m_fSelectedOpacity < 1.0)
				nextSelectOpacity = Math.Clamp(m_fSelectedOpacity + delta, 0.0, 1.0);
			else if (!m_bSelected && m_fSelectedOpacity > 0.0)
				nextSelectOpacity = Math.Clamp(m_fSelectedOpacity - delta, 0.0, 1.0);

			if (nextSelectOpacity != m_fSelectedOpacity)
			{
				m_fSelectedOpacity = nextSelectOpacity;
				m_wSpectatorLabelIconSelected.SetOpacity(m_fSelectedOpacity);
			}
		}

		if (m_fLastIconSize < 0.0 || Math.AbsFloat(scaledIconSize - m_fLastIconSize) >= 0.25)
		{
			m_fLastIconSize = scaledIconSize;
			float halfSize = -scaledIconSize * 0.5;
			if (m_wSpectatorLabelIconSelected)
			{
				FrameSlot.SetSize(m_wSpectatorLabelIconSelected, scaledIconSize, scaledIconSize);
				FrameSlot.SetPos(m_wSpectatorLabelIconSelected, halfSize, halfSize);
			}
			if (m_wSpectatorLabelIcon)
			{
				FrameSlot.SetSize(m_wSpectatorLabelIcon, scaledIconSize, scaledIconSize);
				FrameSlot.SetPos(m_wSpectatorLabelIcon, halfSize, halfSize);
			}
			if (m_wLabelButton)
			{
				FrameSlot.SetSize(m_wLabelButton, scaledIconSize, scaledIconSize);
				FrameSlot.SetPos(m_wLabelButton, halfSize, halfSize);
			}
		}

		if (m_wSpectatorLabel && targetLabelOpacity > 0.0 && m_wSpectatorLabel.IsVisible())
		{
			float labelSizeX, labelSizeY;
			m_wSpectatorLabel.GetScreenSize(labelSizeX, labelSizeY);
			float labelSizeXD = ws.DPIUnscale(labelSizeX);
			float labelPosX = -labelSizeXD * 0.5;
			float labelPosY = -m_fLastIconSize;
			if (!m_bHasLabelPos || Math.AbsFloat(labelPosX - m_fLastLabelPosX) >= 0.25 || Math.AbsFloat(labelPosY - m_fLastLabelPosY) >= 0.25)
			{
				m_fLastLabelPosX = labelPosX;
				m_fLastLabelPosY = labelPosY;
				m_bHasLabelPos = true;
				FrameSlot.SetPos(m_wSpectatorLabel, labelPosX, labelPosY);
			}
		}

		if (!m_bHasRootPos || Math.AbsFloat(screenPosition[0] - m_fLastRootPosX) >= 0.25 || Math.AbsFloat(screenPosition[1] - m_fLastRootPosY) >= 0.25)
		{
			m_fLastRootPosX = screenPosition[0];
			m_fLastRootPosY = screenPosition[1];
			m_bHasRootPos = true;
			FrameSlot.SetPos(m_wRoot, screenPosition[0], screenPosition[1]);
		}

		int targetZOrder = Math.Round(screenPosition[2] * -10000);
		if (m_bForceShowName || m_bSelected)
			targetZOrder = 100;
		if (!m_bHasZOrder || targetZOrder != m_iLastZOrder)
		{
			m_iLastZOrder = targetZOrder;
			m_bHasZOrder = true;
			m_wRoot.SetZOrder(targetZOrder);
		}
	}
	
	bool GetScreenPosition_C(out vector screenPos)
	{
		if (!m_bHasScreenPos)
			return false;
		screenPos = m_vScreenPos;
		return true;
	}

	bool IsStatusTooltipEligible_C()
	{
		if (!m_eEntity || !m_wRoot || !m_bHasScreenPos)
			return false;
		if (!m_wRoot.IsVisibleInHierarchy() || m_wRoot.GetOpacity() <= 0.0)
			return false;
		if (m_fDistanceToIcon > 120.0 && !m_bSelected)
			return false;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return false;

		float screenW = ws.DPIUnscale(ws.GetWidth());
		float screenH = ws.DPIUnscale(ws.GetHeight());
		if (m_vScreenPos[0] < 0 || m_vScreenPos[0] > screenW || m_vScreenPos[1] < 0 || m_vScreenPos[1] > screenH)
			return false;

		return true;
	}

	void UpdateLabel()
	{
		
	}
}