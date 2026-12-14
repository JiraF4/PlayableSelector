// Watcher side of the wire: schemas and frames coming in, put together, decoded and kept in order on
// the sender's clock. PS_FirstPersonBody plays what is here.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonAheadPart
{
    int m_iEpoch;
    int m_iSeq;
    int m_iPart;
    int m_iParts;
    int m_iArrival;
    ref array<int> m_aData = {};
}

class PS_FirstPersonStream
{
    /*
        The delay covers the worst lateness of the window, not a decaying peak: decayed, a frame a server tick
        late every second or so was no longer covered by the next one, and playback ran dry.
    */
    static const int LATENESS_WINDOW_MS = 10000;    // longer than the gaps between late frames
    static const int CLOCK_RESET_GAP_MS = 500;
    static const int MAX_FRAMES = 20;     // the playback delay, up to ~160 ms, at 60 Hz

    // schema being received
    ref array<ref PS_FirstPersonSchemaPart> m_aIncoming = {};     // a schema's parts so far, see PS_FirstPersonSchemaPart::Collect
    /*
        Frames of a schema we do not have yet, played once it is in: the reliable schema can be overtaken by
        its frames. Dropped, they held the old pose for the schema's trip and then jumped.
    */
    static const int MAX_AHEAD_PARTS = 96;
    ref array<ref PS_FirstPersonAheadPart> m_aAheadParts = {};

    ref PS_FirstPersonSchema m_Schema;
    int m_iEpoch = -1;

    // a new schema waits here until its first frame, so the old body keeps playing until then
    ref PS_FirstPersonSchema m_PendingSchema;
    int m_iPendingEpoch = -1;

    // frame being assembled from its parts; the sender's seq runs on across epochs
    int m_iAssemblySeq;
    int m_iAssemblyMask;
    ref array<ref array<int>> m_aAssembly = {};
    int m_iLastSeq;

    ref array<ref PS_FirstPersonFrame> m_aFrames = {};
    float m_fClockOffset;
    bool m_bHasClock;
    bool m_bIsPlaying;                      // the player's: false again when the clock starts over
    int m_iLastArrival;
    float m_fLateness;                      // how much later than the fastest delivery frames have come
    ref array<float> m_aLatenesses = {};    // transit times, now - sent, over LATENESS_WINDOW_MS, oldest first
    ref array<int> m_aLatenessArrivals = {};
    float m_fFramePeriod = 33;

    // what the last delta changed, from its base epoch to its own: those nodes do not blend across it
    ref array<int> m_aTouchedNodes = {};
    int m_iTouchedFrom = -1;
    int m_iTouchedTo = -1;

    int m_iDecodeFailures;
    int m_iChecksumFailures;

    // diagnostics, read and cleared by PS_FirstPersonBody::AddStatsRows
    int m_iStatFrames;
    int m_iStatSwitches;                    // schema changes
    int m_iStatSwitchWaitMax;               // longest the old pose was held across one
    int m_iStatReceiveMs;
    int m_iStatReceiveMax;
    int m_iStatArrivalGapMax;               // longest between two frames coming in

    // the schema whose parts are coming in, -1 for none
    int GetIncomingEpoch()
    {
        if (m_aIncoming.IsEmpty())
            return -1;

        return m_aIncoming[0].m_iEpoch;
    }

    // a new schema on its way, or its first frames here before it: the old pose is held for it
    bool IsSchemaComing(int now, int recentMs)
    {
        if (m_PendingSchema || !m_aIncoming.IsEmpty())
            return true;

        return !m_aAheadParts.IsEmpty() && now - m_aAheadParts[m_aAheadParts.Count() - 1].m_iArrival <= recentMs;
    }

    void OnSchemaPart(PS_FirstPersonSchemaPart part)
    {
        if (!part || part.m_iEpoch == m_iEpoch || part.m_iEpoch == m_iPendingEpoch)
            return;

        bool isComplete;
        if (!PS_FirstPersonSchemaPart.Collect(m_aIncoming, part, isComplete) || !isComplete)
            return;

        int epoch = part.m_iEpoch;
        int baseEpoch = part.m_iBaseEpoch;
        array<int> ints = {};
        array<string> strings = {};
        PS_FirstPersonSchema schema;
        if (PS_FirstPersonSchemaPart.Join(m_aIncoming, ints, strings))
        {
            schema = MakeSchema(epoch, baseEpoch, ints, strings);
        }

        m_aIncoming.Clear();

        if (!schema)
        {
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("rejected body schema epoch %1 (delta on %2)", epoch, baseEpoch), LogLevel.WARNING);
            return;
        }

        if (!m_Schema)
            PromoteSchema(schema, epoch);
        else
        {
            m_PendingSchema = schema;
            m_iPendingEpoch = epoch;
        }

        ReplayAheadParts(epoch);
    }

    /*
        A delta goes on the newest schema we have - the one waiting for its first frame, or the one playing.
        The server hands a watcher the full schema and every delta since, in order, so the base is always
        one of the two.
    */
    protected PS_FirstPersonSchema MakeSchema(int epoch, int baseEpoch, notnull array<int> ints, notnull array<string> strings)
    {
        PS_FirstPersonSchema schema;
        if (baseEpoch < 0)
        {
            schema = new PS_FirstPersonSchema();
            if (!schema.Assemble(ints, strings))
                return null;

            schema.m_iLineage = epoch;
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("body schema epoch %1 baseline %2 words, checksum %3", epoch, schema.m_aBaseline.Count(), schema.GetBaselineChecksum()));
            return schema;
        }

        PS_FirstPersonSchema baseSchema;
        if (m_PendingSchema && m_iPendingEpoch == baseEpoch)
            baseSchema = m_PendingSchema;
        else if (m_Schema && m_iEpoch == baseEpoch)
            baseSchema = m_Schema;

        if (!baseSchema)
        {
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("body delta epoch %1 is on epoch %2, which we do not have (playing %3, pending %4)", epoch, baseEpoch, m_iEpoch, m_iPendingEpoch), LogLevel.WARNING);
            return null;
        }

        schema = baseSchema.CloneSchema();
        if (!schema.ApplyDelta(ints, strings))
            return null;

        return schema;
    }

    protected void KeepAheadPart(int epoch, int seq, int part, int parts, notnull array<int> data, int arrival)
    {
        // only the newest schema's: an older one will never be played
        if (!m_aAheadParts.IsEmpty() && m_aAheadParts[0].m_iEpoch != epoch)
        {
            if (m_aAheadParts[0].m_iEpoch > epoch)
                return;

            m_aAheadParts.Clear();
        }

        if (m_aAheadParts.Count() >= MAX_AHEAD_PARTS)
            m_aAheadParts.RemoveOrdered(0);

        PS_FirstPersonAheadPart kept = new PS_FirstPersonAheadPart();
        kept.m_iEpoch = epoch;
        kept.m_iSeq = seq;
        kept.m_iPart = part;
        kept.m_iParts = parts;
        kept.m_iArrival = arrival;
        kept.m_aData.Copy(data);
        m_aAheadParts.Insert(kept);
    }

    // in arrival order, with their own arrival times so they do not count as late
    protected void ReplayAheadParts(int epoch)
    {
        // a later schema's frames wait for theirs
        if (m_aAheadParts.IsEmpty() || m_aAheadParts[0].m_iEpoch != epoch)
            return;

        array<ref PS_FirstPersonAheadPart> parts = m_aAheadParts;
        m_aAheadParts = new array<ref PS_FirstPersonAheadPart>();

        foreach (PS_FirstPersonAheadPart kept : parts)
        {
            ReceiveFramePart(kept.m_iEpoch, kept.m_iSeq, kept.m_iPart, kept.m_iParts, kept.m_aData, kept.m_iArrival);
        }
    }

    /*
        The sender's clock runs on across an equipment change, so playback carries on: after a delta the
        frames here are kept (KeepFrames), after a full schema they go. Emptying the buffer stopped the
        body at every reload.
    */
    protected void PromoteSchema(PS_FirstPersonSchema schema, int epoch)
    {
        m_aTouchedNodes.Clear();
        m_iTouchedFrom = -1;
        m_iTouchedTo = -1;
        if (m_Schema && m_Schema.m_iLineage == schema.m_iLineage)
        {
            FindTouchedNodes(m_Schema, schema, m_aTouchedNodes);
            m_iTouchedFrom = m_iEpoch;
            m_iTouchedTo = epoch;

            KeepFrames(schema);
        }
        else
            m_aFrames.Clear();

        m_Schema = schema;
        m_iEpoch = epoch;
        m_PendingSchema = null;
        m_iPendingEpoch = -1;
        m_aAssembly.Clear();
        m_iAssemblyMask = 0;
        m_iAssemblySeq = 0;
        m_iLastSeq = 0;
    }

    /*
        Frames decoded on the old schema, kept for the new one: a delta keeps every index and slot
        (PS_FirstPersonSchema::ApplyDelta), and the matrices it appended get the new baseline. They play on the
        body as built for them; PS_FirstPersonBody::Present brings it up to the new schema at its first frame.
    */
    // node or one of its parents changed by the last delta
    bool IsUnderTouched(int node)
    {
        int steps = 0;
        while (node > 0 && node < m_Schema.m_aNodes.Count() && steps < PS_FirstPersonWire.MAX_NODES)
        {
            if (m_aTouchedNodes.Contains(node))
                return true;

            node = m_Schema.m_aNodes[node].m_iParent;
            steps++;
        }

        return false;
    }

    // nodes dropped, added, or hung elsewhere by the delta from previous to schema
    protected static void FindTouchedNodes(PS_FirstPersonSchema previous, PS_FirstPersonSchema schema, notnull array<int> touched)
    {
        int previousCount = previous.m_aNodes.Count();
        foreach (int n, PS_FirstPersonNode node : schema.m_aNodes)
        {
            if (n >= previousCount)
            {
                touched.Insert(n);
                continue;
            }

            PS_FirstPersonNode old = previous.m_aNodes[n];
            if (node.m_bRemoved != old.m_bRemoved || node.m_iParent != old.m_iParent || node.m_sPivot != old.m_sPivot || node.m_Mesh != old.m_Mesh)
                touched.Insert(n);
        }
    }

    protected void KeepFrames(PS_FirstPersonSchema schema)
    {
        int visibleWords = PS_FirstPersonFrame.GetVisibleWordCount(schema.m_aNodes.Count());
        int matrixWords = schema.m_aBaseline.Count();
        foreach (PS_FirstPersonFrame frame : m_aFrames)
        {
            for (int offset = (frame.m_aScales.Count() - PS_FirstPersonWire.FRAME_FIXED) * PS_FirstPersonWire.MATRIX_WORDS; offset < matrixWords; offset += PS_FirstPersonWire.MATRIX_WORDS)
            {
                PS_FirstPersonWire.UnpackMatrix(schema.m_aBaseline, offset, frame);
            }

            // nodes it did not know have no part yet when it plays, see PS_FirstPersonBody::Present
            while (frame.m_aVisible.Count() < visibleWords)
            {
                frame.m_aVisible.Insert(0);
            }
        }
    }

    void OnFramePart(int epoch, int seq, int part, int parts, array<int> data)
    {
        int start = System.GetTickCount();
        ReceiveFramePart(epoch, seq, part, parts, data, start);
        int spent = System.GetTickCount() - start;
        m_iStatReceiveMs += spent;
        if (spent > m_iStatReceiveMax)
            m_iStatReceiveMax = spent;
    }

    protected void ReceiveFramePart(int epoch, int seq, int part, int parts, array<int> data, int arrival)
    {
        if (!data || data.Count() > PS_FirstPersonWire.PART_INTS)
            return;

        // a frame of the pending schema is collected whole before the swap, so the old body plays on
        // until there is a new pose to show
        bool isPending = m_PendingSchema && epoch == m_iPendingEpoch;
        if (!isPending && (!m_Schema || epoch != m_iEpoch))
        {
            if (epoch > m_iEpoch && epoch > m_iPendingEpoch)
                KeepAheadPart(epoch, seq, part, parts, data, arrival);

            return;
        }

        if (parts < 1 || parts > PS_FirstPersonWire.MAX_PARTS || part < 0 || part >= parts)
            return;

        if (!isPending && seq <= m_iLastSeq)
            return;

        if (seq != m_iAssemblySeq || m_aAssembly.Count() != parts)
        {
            // unreliable: an older frame still missing parts is given up on
            if (seq < m_iAssemblySeq)
                return;

            m_iAssemblySeq = seq;
            m_iAssemblyMask = 0;
            m_aAssembly.Clear();
            m_aAssembly.Resize(parts);
        }

        array<int> copy = {};
        copy.Copy(data);
        m_aAssembly[part] = copy;
        m_iAssemblyMask |= 1 << part;

        if (m_iAssemblyMask != (1 << parts) - 1)
            return;

        array<int> packed = {};
        foreach (array<int> piece : m_aAssembly)
        {
            packed.InsertAll(piece);
        }

        m_aAssembly.Clear();
        m_iAssemblyMask = 0;

        PS_FirstPersonSchema frameSchema = m_Schema;
        if (isPending)
            frameSchema = m_PendingSchema;

        array<int> packet = {};
        PS_FirstPersonFrame frame;
        if (PS_FirstPersonWire.Unpack(packed, packet))
            frame = DecodeFrame(packet, frameSchema, epoch);
        if (!frame)
        {
            // every frame failing means the writer and the reader disagree on the layout - a bug here
            m_iDecodeFailures++;
            if (m_iDecodeFailures == 1 || m_iDecodeFailures % 300 == 0)
                PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("dropped %1 undecodable body frames (size %2)", m_iDecodeFailures, packet.Count()), LogLevel.WARNING);
        }

        if (frame)
        {
            if (isPending)
            {
                // how long the old pose was held for want of the new schema; the first schema replaces none
                if (m_Schema)
                {
                    int wait = System.GetTickCount() - m_iLastArrival;
                    m_iStatSwitches++;
                    if (wait > m_iStatSwitchWaitMax)
                        m_iStatSwitchWaitMax = wait;
                }

                PromoteSchema(frameSchema, epoch);
            }

            m_iLastSeq = seq;
            AddFrame(frame, arrival);
        }
    }

    protected PS_FirstPersonFrame DecodeFrame(array<int> packet, PS_FirstPersonSchema schema, int epoch)
    {
        bool isOtherBaseline;
        PS_FirstPersonFrame frame = PS_FirstPersonWire.DecodeFrame(packet, schema, epoch, isOtherBaseline);
        if (isOtherBaseline)
        {
            m_iChecksumFailures++;
            if (m_iChecksumFailures == 1 || m_iChecksumFailures % 100 == 0)
                PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("%1 body frames against another baseline (epoch %2), not used", m_iChecksumFailures, epoch), LogLevel.WARNING);
        }

        return frame;
    }

    /*
        Played back on the sender's clock rather than on arrival: the capture follows the sender's frame
        rate, and arrival adds network jitter on top. The offset tracks the fastest delivery seen.
    */
    protected void AddFrame(PS_FirstPersonFrame frame, int now)
    {
        m_iStatFrames++;
        if (m_bHasClock && now - m_iLastArrival > m_iStatArrivalGapMax)
            m_iStatArrivalGapMax = now - m_iLastArrival;

        if (!m_bHasClock || now - m_iLastArrival > CLOCK_RESET_GAP_MS)
        {
            m_aFrames.Clear();
            m_aLatenesses.Clear();
            m_aLatenessArrivals.Clear();
            m_fLateness = 0;
            m_fClockOffset = now - frame.m_iTime;
            m_bHasClock = true;
            m_bIsPlaying = false;
        }
        else
        {
            if (!m_aFrames.IsEmpty() && frame.m_iTime <= m_aFrames[m_aFrames.Count() - 1].m_iTime)
                return;

            // against the fastest delivery of the window, which stays put: creeping towards late frames read
            // a third of the real spread, and playback ran dry
            m_aLatenesses.Insert(now - frame.m_iTime);
            m_aLatenessArrivals.Insert(now);
            while (now - m_aLatenessArrivals[0] > LATENESS_WINDOW_MS)
            {
                m_aLatenesses.RemoveOrdered(0);
                m_aLatenessArrivals.RemoveOrdered(0);
            }

            float fastest = m_aLatenesses[0];
            float slowest = fastest;
            foreach (float transit : m_aLatenesses)
            {
                if (transit < fastest)
                    fastest = transit;

                if (transit > slowest)
                    slowest = transit;
            }

            m_fClockOffset = fastest;
            m_fLateness = slowest - fastest;

            if (!m_aFrames.IsEmpty())
            {
                float period = Math.Clamp(frame.m_iTime - m_aFrames[m_aFrames.Count() - 1].m_iTime, 10, 100);
                m_fFramePeriod += (period - m_fFramePeriod) * 0.1;
            }
        }

        // a replayed frame keeps its own, earlier arrival
        if (now > m_iLastArrival)
            m_iLastArrival = now;
        m_aFrames.Insert(frame);
        while (m_aFrames.Count() > MAX_FRAMES)
            m_aFrames.RemoveOrdered(0);
    }
}
