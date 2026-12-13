modded class SCR_DepthOfFieldEffect
{
    protected static PS_ManualCameraSpectator s_PS_DofCamera;
    protected static bool s_bPS_RestorePlayerDof;
    protected static ref SCR_DepthOfFieldEffect s_PS_DefaultDof;

    static SCR_DepthOfFieldEffect PS_GetSpectatorEffect()
    {
        SCR_ScreenEffectsManager manager = SCR_ScreenEffectsManager.GetScreenEffectsDisplay();
        if (manager)
        {
            SCR_DepthOfFieldEffect effect = SCR_DepthOfFieldEffect.Cast(manager.GetEffect(SCR_DepthOfFieldEffect));
            if (effect)
                return effect;
        }

        // a spectator can have no player HUD: vanilla's attribute defaults then
        if (!s_PS_DefaultDof)
        {
            Resource defaults = BaseContainerTools.CreateContainer("SCR_DepthOfFieldEffect");
            if (defaults && defaults.IsValid())
                s_PS_DefaultDof = SCR_DepthOfFieldEffect.Cast(
                    BaseContainerTools.CreateInstanceFromContainer(defaults.GetResource().ToBaseContainer()));
        }

        return s_PS_DefaultDof;
    }

    void PS_BindSpectatorDof(notnull PS_ManualCameraSpectator camera, int cameraIndex, DepthOfFieldTypes type, int focusDistance)
    {
        s_PS_DofCamera = camera;
        PS_SetNearDofValues(type, focusDistance);

        BaseWorld world = camera.GetWorld();
        if (type == DepthOfFieldTypes.SIMPLE)
            world.SetCameraPostProcessEffect(cameraIndex, DEPTH_OF_FIELD_PRIORITY, PostProcessEffectType.DepthOfField, DOF_NORMAL_EMAT);
        else
            world.SetCameraPostProcessEffect(cameraIndex, DEPTH_OF_FIELD_PRIORITY, PostProcessEffectType.DepthOfFieldBokeh, DOF_BOKEH_EMAT);
    }

    void PS_SetNearDofValues(DepthOfFieldTypes type, int focusDistance)
    {
        // vanilla's death blur off, then the live ADS effect's parameters
        super.ClearEffects();
        if (type == DepthOfFieldTypes.SIMPLE)
        {
            s_fFocalDistance = FOCALDISTANCE_INTENSITY;
            s_fFocalChange = SIMPLEDOF_FOCALCHANGE_MAX;
            s_fFocalChangeNear = STANDARD_FOCALCHANGE_NEAR;
            s_bSkipFar = true;
            s_bEnableDOF = true;
        }
        else
        {
            if (focusDistance < 0)
                focusDistance = FOCUSDISTANCE_MULTIPIER;

            s_fFocusDistance = focusDistance;
            s_fFocalLengthNear = m_iFocalLengthNearIntensity;
            s_bEnableDOFBokeh = true;
        }
    }

    void PS_UnbindSpectatorDof(notnull PS_ManualCameraSpectator camera, int cameraIndex)
    {
        if (s_PS_DofCamera != camera)
            return;

        camera.GetWorld().SetCameraPostProcessEffect(cameraIndex, DEPTH_OF_FIELD_PRIORITY, PostProcessEffectType.None, string.Empty);
        super.ClearEffects();
        s_PS_DofCamera = null;
        s_bPS_RestorePlayerDof = true;
    }

    protected static bool PS_IsSpectatorDofCameraActive()
    {
        if (!s_PS_DofCamera)
            return false;

        CameraManager manager = GetGame().GetCameraManager();
        return manager && manager.CurrentCamera() == s_PS_DofCamera;
    }

    override void SettingsChanged()
    {
        if (!PS_IsSpectatorDofCameraActive())
            super.SettingsChanged();
    }

    override void UpdateEffect(float timeSlice)
    {
        if (PS_IsSpectatorDofCameraActive())
            return;

        if (s_bPS_RestorePlayerDof)
        {
            PlayerController controller = GetGame().GetPlayerController();
            if (controller && controller.GetPlayerCamera() && GetGame().GetCameraManager().CurrentCamera() == controller.GetPlayerCamera())
            {
                s_bPS_RestorePlayerDof = false;
                super.SettingsChanged();
            }
        }

        super.UpdateEffect(timeSlice);
    }
}
