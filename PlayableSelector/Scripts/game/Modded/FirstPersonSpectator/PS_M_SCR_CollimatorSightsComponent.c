/*
    On the machine that controls the weapon the reticle scale is a constant of the sight - 19.00000 for a
    vanilla collimator, 2.3695 for an RHS holographic, unmoved by aiming, zoom or camera FOV - so it is
    captured and streamed. Why the engine's own value is unusable for a proxy, and what is done with this
    one, is in PS_FirstPersonSpectatorView::CorrectCollimatorReticle.
*/
modded class SCR_CollimatorSightsComponent
{
    // the whole reticle placement, for the spectator body - see PS_FirstPersonOptic
    protected static SCR_CollimatorSightsComponent s_PS_LocalReticleSights;
    protected static ref array<float> s_aPS_LocalReticle = {};

    // both measured sights report the horizontal and vertical scales equal to five decimals
    static float PS_GetLocalReticleScale()
    {
        if (s_aPS_LocalReticle.Count() < 3)
            return 0;

        return s_aPS_LocalReticle[2];
    }

    /*
        Spectated player: the COLLIMATOR values, see PS_FirstPersonOptic. False, leaving values alone, unless
        these are the sights the engine last placed a reticle for here.
    */
    bool PS_WriteOpticValues(notnull array<float> values)
    {
        if (this != s_PS_LocalReticleSights || s_aPS_LocalReticle.Count() != PS_FirstPersonOptic.COLLIMATOR_UV_VALUES || !m_managerComponent)
            return false;

        values.Copy(s_aPS_LocalReticle);

        // partial ADS hiding answers to the player's eye, not the watcher's proxy
        int alphaTest;
        ParametricMaterialInstanceComponent material = ParametricMaterialInstanceComponent.Cast(GetOwner().FindComponent(ParametricMaterialInstanceComponent));
        if (material)
            alphaTest = material.GetUserAlphaTestParam();

        values.Insert(alphaTest);

        // the native auto-brightness belongs to the controlling player's view
        values.Insert(m_managerComponent.m_fEmissiveLV);
        values.Insert(m_managerComponent.m_fAlphaMul);
        return true;
    }

    override void UpdateReticlePosition(float u, float v, float uScale, float vScale)
    {
        if (PS_FirstPersonSpectatorView.IsSpectateActive())
        {
            PS_FirstPersonSpectatorView.CorrectCollimatorReticle(this, u, v, uScale, vScale);
        }
        else
        {
            s_PS_LocalReticleSights = this;
            s_aPS_LocalReticle = { u, v, uScale, vScale };
        }

        super.UpdateReticlePosition(u, v, uScale, vScale);
    }
}

// a body part's sight has no native lifecycle to switch its reticle off: dark from the start, even when
// OnPostInit runs after the mesh was set
modded class SCR_CollimatorControllerComponent
{
    override void OnPostInit(IEntity owner)
    {
        super.OnPostInit(owner);
        if (PS_FirstPersonBodyPart.Cast(owner))
            PS_HideBodyReticle();
    }

    void PS_HideBodyReticle()
    {
        SetReticleBrightnessScale(0);
        SetReticleColors(vector.Zero, vector.Zero);
        SetReticleBrightness(0);
        UpdateUVCoordinates(2, 2, 1, 1);
    }
}
