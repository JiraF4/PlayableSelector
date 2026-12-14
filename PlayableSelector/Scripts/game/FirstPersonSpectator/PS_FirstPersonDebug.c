// Label and value columns of a debug panel section, kept apart so the values line up.
class PS_FirstPersonDebugRows
{
    ref array<string> m_aLabels = {};
    ref array<string> m_aValues = {};

    void Add(string label, string value)
    {
        m_aLabels.Insert(label);
        m_aValues.Insert(value);
    }
}

/*
    Every first person spectate log line: one prefix and who wrote it, so a log filters down to them and the
    server's and both clients' lines read side by side.
        [FirstPersonSpec] watcher #2 on #3 | 10 s | Frames: 60/s in, 144/s shown, stalls 0
*/
class PS_FirstPersonLog
{
    static void Write(string who, string text, LogLevel level = LogLevel.NORMAL)
    {
        Print(string.Format("[FirstPersonSpec] %1 | %2", who, text), level);
    }

    static void WriteRows(string who, string section, notnull PS_FirstPersonDebugRows rows)
    {
        foreach (int i, string label : rows.m_aLabels)
        {
            Write(who, string.Format("%1 | %2: %3", section, label, rows.m_aValues[i]));
        }
    }

    static string Sender()
    {
        return string.Format("sender #%1", SCR_PlayerController.GetLocalPlayerId());
    }

    static string Watcher()
    {
        return string.Format("watcher #%1 on #%2", SCR_PlayerController.GetLocalPlayerId(), PS_FirstPersonSpectatorView.GetInstance().GetTargetPlayerId());
    }
}

/*
    What the first person spectate debug panel shows. Players send screenshots rather than logs, so this
    is what a bug report needs. Collected once per REFRESH_MS, so the numbers stand still long enough to
    read; frame counts are taken every frame in between.
*/
class PS_FirstPersonDebug
{
    protected static const int REFRESH_MS = 1000;

    string m_sHeader;
    string m_sSights;       // empty while not aiming
    ref PS_FirstPersonDebugRows m_Target;
    ref PS_FirstPersonDebugRows m_Network;
    ref PS_FirstPersonDebugRows m_Body;
    ref PS_FirstPersonDebugRows m_Window;

    protected int m_iWindowStart;
    protected int m_iLastFrame;
    protected int m_iFrames;
    protected int m_iLongestFrame;
    protected int m_iCameraFramesAtStart;

    // called every frame while shown; true when a window is over and the sections were collected again
    bool Update(notnull PS_FirstPersonSpectatorView view)
    {
        int now = System.GetTickCount();
        int frameMs = now - m_iLastFrame;
        m_iLastFrame = now;

        // not called for a while: the window would count the gap as a frame
        if (frameMs > REFRESH_MS)
        {
            StartWindow(now, view);
            return false;
        }

        m_iFrames++;
        if (frameMs > m_iLongestFrame)
            m_iLongestFrame = frameMs;

        if (now - m_iWindowStart < REFRESH_MS)
            return false;

        Collect(view, (now - m_iWindowStart) / 1000.0);
        StartWindow(now, view);
        return true;
    }

    protected void StartWindow(int now, notnull PS_FirstPersonSpectatorView view)
    {
        m_iWindowStart = now;
        m_iFrames = 0;
        m_iLongestFrame = 0;
        m_iCameraFramesAtStart = view.GetCameraFrameCount();
    }

    protected void Collect(notnull PS_FirstPersonSpectatorView view, float seconds)
    {
        float frames = Math.Max(m_iFrames, 1);
        m_sHeader = string.Format("%1  you #%2  %3 fps, frame %4/%5 ms", SCR_DateTimeHelper.GetTimeLocal(), SCR_PlayerController.GetLocalPlayerId(),
            Math.Round(m_iFrames / seconds), (seconds * 1000 / frames).ToString(1, 1), m_iLongestFrame);

        m_Target = new PS_FirstPersonDebugRows();
        m_Target.Add("Player", string.Format("%1  #%2", view.GetTargetName(), view.GetTargetPlayerId()));
        m_Target.Add("Shown by", view.GetModeInfo());
        m_Target.Add("State", string.Format("%1 (%2), fov %3/%4", BuildStateText(view.GetStateFlags()), view.GetStateFlags(), view.GetFov().ToString(1, 1), view.GetTargetFocusFov().ToString(1, 1)));

        // the context names internal states of somebody else's UI, admins only
        if (PS_FirstPersonAccess.IsPrivilegedLocal() && view.GetTargetContext() != "-")
            m_Target.Add("Context", view.GetTargetContext());

        m_sSights = string.Empty;
        if ((view.GetStateFlags() & PS_EFirstPersonStateFlags.ADS) != 0)
            m_sSights = view.GetSightsInfo() + "\n" + view.GetOverlayGeometryInfo();

        m_Network = new PS_FirstPersonDebugRows();
        string ping = "-";
        RplConnectionStats connection = Replication.GetConnectionStats(RplIdentity.Local());
        if (connection)
            ping = string.Format("%1 ms, loss %2", Math.Round(connection.GetRoundTripTimeInMs()), Math.Round(connection.GetPacketLoss() * 100).ToString() + "%");

        int cameraRate = Math.Round((view.GetCameraFrameCount() - m_iCameraFramesAtStart) / seconds);
        string camera = "camera not streaming";
        if (cameraRate > 0 || view.GetSampleCount() > 0)
            camera = string.Format("camera %1/s, %2 samples, %3 ms ago", cameraRate, view.GetSampleCount(), view.GetCameraFrameAge());

        m_Network.Add("Ping", ping + "; " + camera);

        m_Body = view.GetBody().GetDebugRows();

        m_Window = view.GetStatsRows();
        if (!m_Window)
        {
            m_Window = new PS_FirstPersonDebugRows();
            m_Window.Add("-", "collecting");
        }
    }

    protected string BuildStateText(int flags)
    {
        array<string> parts = {};

        if ((flags & PS_EFirstPersonStateFlags.ADS) != 0)
            parts.Insert("ADS");
        if ((flags & PS_EFirstPersonStateFlags.SCOPE_2D) != 0)
            parts.Insert("2D scope");
        if ((flags & PS_EFirstPersonStateFlags.BINOCULARS) != 0)
            parts.Insert("binoculars");
        if ((flags & PS_EFirstPersonStateFlags.THIRD_PERSON) != 0)
            parts.Insert("3rd");
        if ((flags & PS_EFirstPersonStateFlags.IN_VEHICLE) != 0)
            parts.Insert("vehicle");
        if ((flags & PS_EFirstPersonStateFlags.UNCONSCIOUS) != 0)
            parts.Insert("unconscious");

        if ((flags & PS_EFirstPersonStateFlags.WORLD_SPACE) != 0)
            parts.Insert("world");
        else if ((flags & PS_EFirstPersonStateFlags.RELATIVE_TO_HAND) != 0)
            parts.Insert("hand");
        else
            parts.Insert("character");

        return SCR_StringHelper.Join(", ", parts);
    }
}
