/*
    Pose protocol, no engine entities here.
    Schema (reliable): nodes, skeletons and a fixed baseline pose, in PS_FirstPersonSchemaPart pieces. Sent whole
    once, then as deltas on equipment changes (PS_FirstPersonSchema::ApplyDelta). The server keeps the full one
    and the deltas since for watchers joining later (PS_FirstPersonSpectatorComponent::ServerAddWatcher).
    Frame (unreliable): header, optic, visibility, changed matrices, as ints (PS_FirstPersonWire::Pack).
    Matrices are against the baseline, not the previous frame, so a lost frame costs nothing later.
    The epoch identifies the equipment, not a build version.
*/
//------------------------------------------------------------------------------------------------
// Wire format
//------------------------------------------------------------------------------------------------
class PS_FirstPersonWire
{
    static const int MATRIX_WORDS = 7;
    static const int HEADER_WORDS = 27;
    // packed ints in a frame part, 1 KB: fewer, bigger parts, as each of them lost or late holds the frame up
    static const int PART_INTS = 256;
    static const int MAX_PARTS = 28;           // a frame's part mask is one int
    // room for a turret around a station, see PS_FirstPersonSchema::GetScene
    static const int MAX_NODES = 192;
    static const int MAX_MATRICES = 1536;
    static const int MAX_SCHEMA_PARTS = 256;
    /*
        A reliable RPC much over ~8 KB goes out fragmented and can hold the connection up. Every reload and
        grenade sends a schema, so it goes in pieces well under that.
    */
    static const int SCHEMA_PART_BYTES = 6000;

    // decoded frames keep the root, the eye and the anchor in front of the streamed matrices
    static const int FRAME_ROOT = 0;
    static const int FRAME_EYE = 1;
    static const int FRAME_ANCHOR = 2;
    static const int FRAME_FIXED = 3;

    // optic state that the watcher can not work out against a body, see PS_FirstPersonOptic
    static const int MAX_OPTIC_VALUES = 32;

    /*
        Floats go as integers: times a scale, rounded. The scale is the step; an int holds ~2.1e9, so it
        also sets the largest value.
    */
    protected static const float ROTATION_SCALE = 1000000;     // quaternion components, all within 1: ~1e-6 rad
    protected static const float VALUE_SCALE = 1000000;        // everything within 2147: micrometres, degrees, optic values
    protected static const float ROOT_POSITION_SCALE = 16384;  // a world position: 61 um steps, up to 131 km out

    /*
        A frame's words as bytes, four to an int, for a plain array<int> RPC argument: the engine carries
        that natively, so the server relays a frame without script per word. Each word zigzag (a small
        negative is a small number), then 7 bits a byte with the high bit set while more follow - most
        take 1 to 3 bytes. The count goes first; the last int is padded with zeros.
    */
    static void Pack(notnull array<int> words, notnull array<int> packed)
    {
        int current, shift;
        PackWord(words.Count(), current, shift, packed);
        foreach (int word : words)
        {
            PackWord(word, current, shift, packed);
        }

        if (shift > 0)
            packed.Insert(current);
    }

    protected static void PackWord(int value, inout int current, inout int shift, notnull array<int> packed)
    {
        int sign = 0;
        if (value < 0)
            sign = -1;

        int rest = (value << 1) ^ sign;
        while (true)
        {
            int octet = rest & 0x7F;
            rest = (rest >> 7) & 0x01FFFFFF;     // no unsigned ints: the sign bit must not come back in
            if (rest != 0)
                octet = octet | 0x80;

            current = current | (octet << shift);
            shift += 8;
            if (shift == 32)
            {
                packed.Insert(current);
                current = 0;
                shift = 0;
            }

            if (rest == 0)
                return;
        }
    }

    // packed and cut into parts of PART_INTS; returns how many ints that came to
    static int PackParts(notnull array<int> words, notnull array<ref array<int>> pieces)
    {
        array<int> packed = {};
        Pack(words, packed);
        if (packed.Count() <= PART_INTS)
        {
            pieces.Insert(packed);
            return packed.Count();
        }

        array<int> piece;
        foreach (int packedInt : packed)
        {
            if (!piece || piece.Count() >= PART_INTS)
            {
                piece = {};
                pieces.Insert(piece);
            }

            piece.Insert(packedInt);
        }

        return packed.Count();
    }

    // relayed from another client: false unless it reads as exactly what Pack writes
    static bool Unpack(notnull array<int> packed, notnull array<int> words)
    {
        int bytes = packed.Count() * 4;
        int at = 0;
        int count;
        if (!UnpackWord(packed, bytes, at, count) || count < 0 || count > bytes)
            return false;

        for (int i = 0; i < count; i++)
        {
            int value;
            if (!UnpackWord(packed, bytes, at, value))
                return false;

            words.Insert(value);
        }

        return true;
    }

    protected static bool UnpackWord(notnull array<int> packed, int bytes, inout int at, out int value)
    {
        int rest = 0;
        for (int shift = 0; shift < 35; shift += 7)
        {
            if (at >= bytes)
                return false;

            int octet = (packed[at / 4] >> ((at % 4) * 8)) & 0xFF;
            at++;
            rest = rest | ((octet & 0x7F) << shift);
            if (octet < 0x80)
            {
                value = ((rest >> 1) & 0x7FFFFFFF) ^ -(rest & 1);
                return true;
            }
        }

        return false;
    }

    /*
        Of the baseline a frame is against, sent along: the watcher's must be the very same, or the frame is
        not used. The rest of a frame is exact integer differences on it, so that is all that can differ.
    */
    static int Checksum(notnull array<int> words)
    {
        int sum = words.Count();
        foreach (int word : words)
        {
            sum = sum * 31 + word;
        }

        return sum;
    }

    /*
        The changed matrices after the changed count and the checksum, back onto a copy of the baseline. Each
        is one word - the gap to the previous changed one, shifted over a mask of which of its words differ
        from the baseline - and those words' differences, see PS_FirstPersonRecorder::Capture. False unless that
        is exactly the rest.
    */
    static bool UnpackChanges(notnull array<int> packet, int cursor, notnull array<int> baseline, int changed, notnull array<int> indices, notnull array<int> matrices)
    {
        int count = packet.Count();
        int matrixCount = baseline.Count() / MATRIX_WORDS;
        if (changed < 0 || changed > matrixCount)
            return false;

        int index = -1;
        for (int i = 0; i < changed; i++)
        {
            if (cursor >= count)
                return false;

            int gapAndMask = packet[cursor++];
            if (gapAndMask < 0)
                return false;

            int gap = gapAndMask >> MATRIX_WORDS;
            int mask = gapAndMask & ((1 << MATRIX_WORDS) - 1);
            if (gap >= matrixCount || mask == 0)
                return false;

            index += gap + 1;
            if (index >= matrixCount)
                return false;

            indices.Insert(index);
            int at = index * MATRIX_WORDS;
            for (int w = 0; w < MATRIX_WORDS; w++)
            {
                int word = baseline[at + w];
                if (mask & (1 << w))
                {
                    if (cursor >= count)
                        return false;

                    word += packet[cursor++];
                }

                matrices.Insert(word);
            }
        }

        return cursor == count;
    }

    static int RoundToInt(float value)
    {
        int rounded = Math.Round(value);
        return rounded;
    }

    // w is kept non negative, so that the precise header encoding has one sign for each rotation
    protected static void ToQuat(vector tm[4], out float q[4], out float scale)
    {
        scale = tm[0].Length();

        vector rotation[4];
        if (scale > 0.000001)
        {
            rotation[0] = tm[0] / scale;
            rotation[1] = tm[1] / scale;
            rotation[2] = tm[2] / scale;
        }
        else
        {
            Math3D.MatrixIdentity4(rotation);
        }

        Math3D.MatrixToQuat(rotation, q);
        Math3D.QuatNormalize(q);

        if (q[3] < 0)
        {
            for (int i = 0; i < 4; i++)
                q[i] = -q[i];
        }
    }

    /*
        A bone or an attachment against its parent: the three smallest quaternion components, the position,
        and the scale with the left-out component's index in its two low bits. Leaving out w breaks down near
        a half turn (w near 0), where the mirrored left arm sits; the largest component is at least 0.5, so
        rebuilding it is always well conditioned.
    */
    static void PackMatrix(vector tm[4], notnull array<int> words)
    {
        int at = words.Count();
        words.Resize(at + MATRIX_WORDS);
        PackMatrixAt(tm, words, at, null);
    }

    // written over words[at] on; returns a mask of those that differ from baseline there, 0 without one
    static int PackMatrixAt(vector tm[4], notnull array<int> words, int at, array<int> baseline)
    {
        float q[4];
        float scale;
        ToQuat(tm, q, scale);

        int largest = 0;
        for (int i = 1; i < 4; i++)
        {
            if (Math.AbsFloat(q[i]) > Math.AbsFloat(q[largest]))
                largest = i;
        }

        // q and -q are the same rotation; flip so that the one left out is positive
        float sign = 1;
        if (q[largest] < 0)
            sign = -1;

        int w = at;
        for (int c = 0; c < 4; c++)
        {
            if (c == largest)
                continue;

            int component = Math.Round(q[c] * sign * ROTATION_SCALE);
            words[w] = component;
            w++;
        }

        for (int axis = 0; axis < 3; axis++)
        {
            int position = Math.Round(tm[3][axis] * VALUE_SCALE);
            words[w] = position;
            w++;
        }

        int scaleUnits = Math.Round(scale * VALUE_SCALE);
        words[w] = scaleUnits * 4 + largest;
        if (!baseline)
            return 0;

        int mask = 0;
        for (int k = 0; k < MATRIX_WORDS; k++)
        {
            if (words[at + k] != baseline[at + k])
                mask |= 1 << k;
        }

        return mask;
    }

    static void UnpackMatrix(notnull array<int> words, int offset, notnull PS_FirstPersonFrame frame)
    {
        float q[4];
        vector position;
        float scale;
        DecodeMatrix(words, offset, q, position, scale);
        for (int j = 0; j < 4; j++)
            frame.m_aQuats.Insert(q[j]);

        frame.m_aPositions.Insert(position);
        frame.m_aScales.Insert(scale);
    }

    // over what the frame already holds for that matrix - slot counts the frame's fixed transforms too
    static void UnpackMatrixAt(notnull array<int> words, int offset, notnull PS_FirstPersonFrame frame, int slot)
    {
        float q[4];
        vector position;
        float scale;
        DecodeMatrix(words, offset, q, position, scale);
        for (int j = 0; j < 4; j++)
            frame.m_aQuats[slot * 4 + j] = q[j];

        frame.m_aPositions[slot] = position;
        frame.m_aScales[slot] = scale;
    }

    protected static void DecodeMatrix(notnull array<int> words, int offset, out float q[4], out vector position, out float scale)
    {
        int tail = words[offset + 6];
        int largest = tail & 3;

        float sum = 0;
        int read = 0;
        for (int i = 0; i < 4; i++)
        {
            if (i == largest)
                continue;

            q[i] = words[offset + read] / ROTATION_SCALE;
            sum += q[i] * q[i];
            read++;
        }

        q[largest] = Math.Sqrt(Math.Max(0, 1 - sum));
        Math3D.QuatNormalize(q);

        position = Vector(words[offset + 3], words[offset + 4], words[offset + 5]) / VALUE_SCALE;
        // never negative, so dividing drops the two index bits exactly
        int scaleUnits = tail / 4;
        scale = scaleUnits / VALUE_SCALE;
    }

    // the root, the eye and the sight: all four quaternion components, not rebuilt from three
    static void PackPrecise(vector tm[4], float positionScale, notnull array<int> words)
    {
        float q[4];
        float scale;
        ToQuat(tm, q, scale);

        for (int axis = 0; axis < 3; axis++)
            words.Insert(RoundToInt(tm[3][axis] * positionScale));

        for (int i = 0; i < 4; i++)
            words.Insert(RoundToInt(q[i] * ROTATION_SCALE));
    }

    static void UnpackPrecise(notnull array<int> words, int offset, float positionScale, notnull PS_FirstPersonFrame frame)
    {
        frame.m_aPositions.Insert(Vector(words[offset], words[offset + 1], words[offset + 2]) / positionScale);

        float q[4];
        for (int i = 0; i < 4; i++)
            q[i] = words[offset + 3 + i] / ROTATION_SCALE;

        Math3D.QuatNormalize(q);
        for (int j = 0; j < 4; j++)
            frame.m_aQuats.Insert(q[j]);

        frame.m_aScales.Insert(1);
    }

    /*
        sight: the node owning the current sights, 0 for none. eye is against it, sightInRoot is where it
        sits in the character, exactly: the bones that carry it are quantised, this is not, and the watcher
        lines the body up on it so that bone rounding can not move the aim.

        turretScene: the body is a turret station's branch with the character in it, not the character
        alone (PS_FirstPersonSchema::GetScene).
        hosted: the root is local to the real entity the body's root sits on - a seat's vehicle, or the
        hull carrying the turret - which is there on the watcher as well, see PS_FirstPersonRecorder::Capture.
        stateFlags: PS_EFirstPersonStateFlags; while body frames go out the camera stream is not sent.
    */
    static void PackHeader(int time, int sight, float fov, float nearPlane, vector root[4], vector eye[4], vector sightInRoot[4], bool hosted, bool turretScene, int stateFlags, notnull array<int> words)
    {
        words.Insert(time);
        words.Insert(sight);
        words.Insert(RoundToInt(fov * VALUE_SCALE));
        PackPrecise(root, ROOT_POSITION_SCALE, words);
        PackPrecise(eye, VALUE_SCALE, words);
        PackPrecise(sightInRoot, VALUE_SCALE, words);
        words.Insert(RoundToInt(nearPlane * VALUE_SCALE));
        words.Insert(stateFlags);
        int sceneWord = 0;
        if (hosted)
            sceneWord |= 1;

        if (turretScene)
            sceneWord |= 2;

        words.Insert(sceneWord);
    }

    // [0] time, [1] sight node, [2] fov, root, eye and sight at 7 words each, [24] near plane, [25] state
    // flags, [26] hosted 1 | turret scene 2; the epoch goes beside the frame, see PS_FirstPersonSpectatorComponent::SendBodyFrame
    static void UnpackHeader(notnull array<int> words, notnull PS_FirstPersonFrame frame)
    {
        frame.m_iTime = words[0];
        frame.m_iAnchor = words[1];
        frame.m_fFov = words[2] / VALUE_SCALE;
        UnpackPrecise(words, 3, ROOT_POSITION_SCALE, frame);
        UnpackPrecise(words, 10, VALUE_SCALE, frame);
        UnpackPrecise(words, 17, VALUE_SCALE, frame);
        frame.m_fNearPlane = words[24] / VALUE_SCALE;
        frame.m_iFlags = words[25];
        frame.m_bHosted = (words[26] & 1) != 0;
        frame.m_bTurretScene = (words[26] & 2) != 0;
    }

    // [kind, sight node, count, values...]; an overlay needs no node - a turret's sights are not in the body
    static void PackOptic(PS_FirstPersonOptic optic, int sightNode, notnull array<int> words)
    {
        if (!optic || optic.m_iKind == PS_FirstPersonOptic.NONE || (sightNode < 0 && optic.m_iKind != PS_FirstPersonOptic.OVERLAY) || optic.m_aValues.Count() > MAX_OPTIC_VALUES)
        {
            words.Insert(PS_FirstPersonOptic.NONE);
            words.Insert(-1);
            words.Insert(0);
            return;
        }

        words.Insert(optic.m_iKind);
        words.Insert(sightNode);
        words.Insert(optic.m_aValues.Count());
        foreach (float value : optic.m_aValues)
        {
            words.Insert(RoundToInt(value * VALUE_SCALE));
        }
    }

    // returns the cursor past the block, or -1 when it does not fit what an optic block may be
    static int UnpackOptic(notnull array<int> words, int cursor, int nodeCount, notnull PS_FirstPersonFrame frame)
    {
        if (cursor + 3 > words.Count())
            return -1;

        frame.m_iOpticKind = words[cursor];
        frame.m_iSightNode = words[cursor + 1];
        int count = words[cursor + 2];
        cursor += 3;

        if (frame.m_iOpticKind < PS_FirstPersonOptic.NONE || frame.m_iOpticKind > PS_FirstPersonOptic.OVERLAY)
            return -1;

        if (count < 0 || count > MAX_OPTIC_VALUES || cursor + count > words.Count() || frame.m_iSightNode < -1 || frame.m_iSightNode >= nodeCount)
            return -1;

        if (frame.m_iOpticKind != PS_FirstPersonOptic.NONE && ((frame.m_iSightNode < 0 && frame.m_iOpticKind != PS_FirstPersonOptic.OVERLAY) || count != PS_FirstPersonOptic.GetValueCount(frame.m_iOpticKind)))
            return -1;

        for (int i = 0; i < count; i++)
        {
            frame.m_aOptic.Insert(words[cursor + i] / VALUE_SCALE);
        }

        return cursor + count;
    }

    /*
        A frame, in this order: the header (PackHeader), the optic (PackOptic), which nodes are visible
        (PackVisibility), then the matrices that moved off the schema's baseline (PackChanges).
        DecodeFrame reads it back.
    */
    static void PackVisibility(notnull array<bool> visible, notnull array<int> words)
    {
        int visibleWords = PS_FirstPersonFrame.GetVisibleWordCount(visible.Count());
        words.Insert(visibleWords);
        for (int word = 0; word < visibleWords; word++)
        {
            int bits = 0;
            for (int bit = 0; bit < PS_FirstPersonFrame.VISIBLE_BITS; bit++)
            {
                int node = word * PS_FirstPersonFrame.VISIBLE_BITS + bit;
                if (node < visible.Count() && visible[node])
                    bits |= 1 << bit;
            }

            words.Insert(bits);
        }
    }

    /*
        Only what moved away from the baseline - static attachments, idle bones and dropped nodes cost
        nothing - and of that only the words that moved, as their difference: small numbers, which Pack
        sends in few bytes. masks: per matrix, which of its words differ (PackMatrixAt). Returns how many
        matrices went.
    */
    static int PackChanges(notnull array<int> matrices, notnull array<int> masks, notnull PS_FirstPersonSchema schema, notnull array<int> words)
    {
        int changedIndex = words.Insert(0);
        words.Insert(schema.GetBaselineChecksum());
        int changed;
        int previous = -1;
        array<int> baseline = schema.m_aBaseline;
        foreach (int index, int mask : masks)
        {
            if (mask == 0)
                continue;

            int offset = index * MATRIX_WORDS;
            // one word, see UnpackChanges: the gap fits ~24 bits over the mask's 7
            words.Insert(((index - previous - 1) << MATRIX_WORDS) | mask);
            for (int c = 0; c < MATRIX_WORDS; c++)
            {
                if (mask & (1 << c))
                    words.Insert(matrices[offset + c] - baseline[offset + c]);
            }

            previous = index;
            changed++;
        }

        words[changedIndex] = changed;
        return changed;
    }

    // relayed from another client: null unless it reads as exactly what the Pack functions above write
    static PS_FirstPersonFrame DecodeFrame(notnull array<int> packet, notnull PS_FirstPersonSchema schema, int epoch, out bool isOtherBaseline)
    {
        isOtherBaseline = false;
        int count = packet.Count();
        if (count < HEADER_WORDS + 2)
            return null;

        int nodeCount = schema.m_aNodes.Count();
        int sight = packet[1];
        if (sight < 0 || sight >= nodeCount || schema.m_aNodes[sight].m_bRemoved)
            return null;

        PS_FirstPersonFrame frame = new PS_FirstPersonFrame();
        frame.m_iEpoch = epoch;
        UnpackHeader(packet, frame);
        if (!(frame.m_fFov >= 1 && frame.m_fFov <= 150) || !(frame.m_fNearPlane >= 0 && frame.m_fNearPlane <= 10))
            return null;

        int cursor = UnpackOptic(packet, HEADER_WORDS, nodeCount, frame);
        if (cursor < 0 || cursor >= count || (frame.m_iSightNode >= 0 && schema.m_aNodes[frame.m_iSightNode].m_bRemoved))
            return null;

        int visibleWords = packet[cursor++];
        if (visibleWords != PS_FirstPersonFrame.GetVisibleWordCount(nodeCount) || cursor + visibleWords >= count)
            return null;

        for (int v = 0; v < visibleWords; v++)
        {
            frame.m_aVisible.Insert(packet[cursor++]);
        }

        int changed = packet[cursor++];
        if (cursor >= count)
            return null;

        int checksum = packet[cursor++];
        array<int> indices = {};
        array<int> matrices = {};
        if (!UnpackChanges(packet, cursor, schema.m_aBaseline, changed, indices, matrices))
            return null;

        if (checksum != schema.GetBaselineChecksum())
        {
            isOtherBaseline = true;
            return null;
        }

        // the baseline as decoded once, then only what changed over it
        PS_FirstPersonFrame baselinePose = schema.GetBaselinePose();
        frame.m_aQuats.InsertAll(baselinePose.m_aQuats);
        frame.m_aPositions.InsertAll(baselinePose.m_aPositions);
        frame.m_aScales.InsertAll(baselinePose.m_aScales);
        foreach (int i, int index : indices)
        {
            UnpackMatrixAt(matrices, i * MATRIX_WORDS, frame, FRAME_FIXED + index);
        }

        return frame;
    }

    static void Blend(notnull PS_FirstPersonFrame a, notnull PS_FirstPersonFrame b, int index, float t, out vector tm[4])
    {
        float qa[4], qb[4], q[4];
        int at = index * 4;
        float dot = 0;
        for (int i = 0; i < 4; i++)
        {
            qa[i] = a.m_aQuats[at + i];
            qb[i] = b.m_aQuats[at + i];
            dot += qa[i] * qb[i];
        }

        // the short way round
        if (dot < 0)
        {
            for (int j = 0; j < 4; j++)
                qb[j] = -qb[j];
        }

        for (int k = 0; k < 4; k++)
            q[k] = qa[k] + (qb[k] - qa[k]) * t;

        Math3D.QuatNormalize(q);
        Math3D.QuatToMatrix(q, tm);

        float scale = Math.Lerp(a.m_aScales[index], b.m_aScales[index], t);
        tm[0] = tm[0] * scale;
        tm[1] = tm[1] * scale;
        tm[2] = tm[2] * scale;
        tm[3] = vector.Lerp(a.m_aPositions[index], b.m_aPositions[index], t);
    }
}

//------------------------------------------------------------------------------------------------
// Schema: what the body is made of. Reliable: sent whole when the body is first built, then as deltas
// on it whenever the equipment changes, see PS_FirstPersonSchema::ApplyDelta.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonNode
{
    // what the watcher has to spawn it with, see PS_FirstPersonBodyParts::BuildBody
    static const int ROLE_PLAIN = 0;
    static const int ROLE_FADED = 1;        // head and headgear: faded by alpha test like vanilla's own, shadow kept
    static const int ROLE_COLLIMATOR = 2;   // owns a collimator, whose reticle reads a controller on the entity drawing it

    ResourceName m_Mesh;
    int m_iParent = -1;
    string m_sPivot;            // bone of the parent this hangs off, by name - ids differ per machine
    int m_iSkeleton = -1;       // whose pose drives this mesh's bones
    int m_iRole;
    string m_sRemap;            // the prefab's material overrides, "$remap 'slot' 'material';..."

    // not sent - worked out the same way on both ends, see PS_FirstPersonSchema::AssignSlots and ApplyDelta
    int m_iMatrix = -1;         // its own transform among the streamed matrices; none for node 0
    bool m_bRemoved;            // dropped by a delta: its index and matrices stay taken until the next full schema

    // one part could show both: the same mesh, materials and role
    bool IsSameMesh(PS_FirstPersonNode other)
    {
        return m_Mesh == other.m_Mesh && m_sRemap == other.m_sRemap && m_iRole == other.m_iRole;
    }

    PS_FirstPersonNode CloneNode()
    {
        PS_FirstPersonNode copy = new PS_FirstPersonNode();
        copy.m_Mesh = m_Mesh;
        copy.m_iParent = m_iParent;
        copy.m_sPivot = m_sPivot;
        copy.m_iSkeleton = m_iSkeleton;
        copy.m_iRole = m_iRole;
        copy.m_sRemap = m_sRemap;
        copy.m_iMatrix = m_iMatrix;
        copy.m_bRemoved = m_bRemoved;
        return copy;
    }
}

/*
    One reliable piece of a schema or of a delta: a run of its ints and strings, see Cut. The server and the
    watcher join them back in order.
*/
class PS_FirstPersonSchemaPart
{
    // a whole schema at PS_FirstPersonWire's limits: 3 + 192 nodes * 3 + 1536 skeletons * 3 + 1536 matrices * 7
    // ints, 192 nodes * 3 strings. A delta never carries more than the schema it makes.
    static const int MAX_INTS = 15939;
    static const int MAX_STRINGS = 576;

    // an estimate: how the engine writes a string is not documented
    static int GetStringBytes(string value)
    {
        return value.Length() + 4;
    }

    int m_iEpoch;
    int m_iBaseEpoch = -1;      // a delta on the schema of this epoch; -1 for a full schema
    int m_iIndex;
    int m_iCount;
    ref array<int> m_aInts = {};
    ref array<string> m_aStrings = {};

    // sent as plain RPC arguments, see PS_FirstPersonSpectatorComponent::SendBodySchema
    static PS_FirstPersonSchemaPart Make(int epoch, int baseEpoch, int index, int count, array<int> ints, array<string> strings)
    {
        if (!ints || !strings || ints.Count() > MAX_INTS || strings.Count() > MAX_STRINGS)
            return null;

        PS_FirstPersonSchemaPart part = new PS_FirstPersonSchemaPart();
        part.m_iEpoch = epoch;
        part.m_iBaseEpoch = baseEpoch;
        part.m_iIndex = index;
        part.m_iCount = count;
        part.m_aInts.Copy(ints);
        part.m_aStrings.Copy(strings);
        return part;
    }

    // cut into pieces of about SCHEMA_PART_BYTES: the ints first, then the strings
    static bool Cut(notnull array<int> ints, notnull array<string> strings, int epoch, int baseEpoch, notnull array<ref PS_FirstPersonSchemaPart> parts)
    {
        parts.Clear();
        if (ints.Count() > MAX_INTS || strings.Count() > MAX_STRINGS)
            return false;

        PS_FirstPersonSchemaPart part = new PS_FirstPersonSchemaPart();
        parts.Insert(part);
        int bytes;
        foreach (int value : ints)
        {
            if (bytes + 4 > PS_FirstPersonWire.SCHEMA_PART_BYTES)
            {
                part = new PS_FirstPersonSchemaPart();
                parts.Insert(part);
                bytes = 0;
            }

            part.m_aInts.Insert(value);
            bytes += 4;
        }

        foreach (string text : strings)
        {
            int textBytes = GetStringBytes(text);
            if (bytes > 0 && bytes + textBytes > PS_FirstPersonWire.SCHEMA_PART_BYTES)
            {
                part = new PS_FirstPersonSchemaPart();
                parts.Insert(part);
                bytes = 0;
            }

            part.m_aStrings.Insert(text);
            bytes += textBytes;
        }

        if (parts.Count() > PS_FirstPersonWire.MAX_SCHEMA_PARTS)
            return false;

        foreach (int index, PS_FirstPersonSchemaPart numbered : parts)
        {
            numbered.m_iEpoch = epoch;
            numbered.m_iBaseEpoch = baseEpoch;
            numbered.m_iIndex = index;
            numbered.m_iCount = parts.Count();
        }

        return true;
    }

    /*
        A schema's parts come reliable and in order, so anything that does not go on with what is collected -
        the tail of a schema whose head never came - is refused. A first part starts afresh. False when
        refused; isComplete comes back true with the last part.
    */
    static bool Collect(notnull array<ref PS_FirstPersonSchemaPart> collected, PS_FirstPersonSchemaPart part, out bool isComplete)
    {
        isComplete = false;
        if (!part || part.m_iCount < 1 || part.m_iCount > PS_FirstPersonWire.MAX_SCHEMA_PARTS || part.m_iIndex < 0 || part.m_iIndex >= part.m_iCount)
            return false;

        if (part.m_iIndex == 0)
            collected.Clear();

        if (part.m_iIndex != collected.Count())
            return false;

        if (part.m_iIndex > 0)
        {
            PS_FirstPersonSchemaPart head = collected[0];
            if (part.m_iEpoch != head.m_iEpoch || part.m_iBaseEpoch != head.m_iBaseEpoch || part.m_iCount != head.m_iCount)
                return false;
        }

        collected.Insert(part);
        isComplete = collected.Count() == part.m_iCount;
        return true;
    }

    // relayed from another client: the totals are checked as they grow
    static bool Join(notnull array<ref PS_FirstPersonSchemaPart> parts, notnull array<int> ints, notnull array<string> strings)
    {
        foreach (PS_FirstPersonSchemaPart part : parts)
        {
            if (ints.Count() + part.m_aInts.Count() > MAX_INTS || strings.Count() + part.m_aStrings.Count() > MAX_STRINGS)
                return false;

            ints.InsertAll(part.m_aInts);
            strings.InsertAll(part.m_aStrings);
        }

        return true;
    }
}

class PS_FirstPersonSchema
{
    protected static const int MAX_REMAP_LENGTH = 4096;

    // a delta's operations, see ApplyDelta
    static const int OP_REMOVE = 1;
    static const int OP_SKELETON = 2;
    static const int OP_NODE = 3;
    static const int OP_MOVE = 4;
    static const int OP_REVIVE = 5;

    ref array<ref PS_FirstPersonNode> m_aNodes = {};

    /*
        Per skeleton: its bone count and a checksum of its bone names in order. The watcher reads the names
        off its own copy of the mesh (PS_FirstPersonBodyParts::ResolveBones) rather than receiving them.
    */
    ref array<int> m_aBoneCounts = {};
    ref array<int> m_aBoneHashes = {};

    /*
        Per skeleton: bones read in model space. A skeleton moved by a BaseProcAnimComponent (weapon parts,
        sights) has its procedural motion only in the final model space pose - its local matrices miss
        it, and what hangs on those bones then drifts against the mesh each its own way.
    */
    ref array<bool> m_aModelSpace = {};

    // per skeleton, where its bones start among the streamed matrices; not sent, see AssignSlots
    ref array<int> m_aFirstMatrix = {};

    // the first frame in full; frames only carry the matrices that differ from it
    ref array<int> m_aBaseline = {};

    /*
        Not sent. The epoch of the full schema this one was built up from by deltas. Within one lineage a
        node keeps its index and its matrices for good, so the watcher only adds to the body it has, see
        PS_FirstPersonBodyParts::ReconcileBody.
    */
    int m_iLineage = -1;
    int m_iDeltas;              // applied since the full schema
    int m_iRemovedNodes;

    // not sent: made on first use, when the baseline is final - a delta goes on a clone, see CloneSchema
    protected bool m_bHasChecksum;
    protected int m_iBaselineChecksum;
    protected ref PS_FirstPersonFrame m_BaselinePose;

    int GetBaselineChecksum()
    {
        if (!m_bHasChecksum)
        {
            m_iBaselineChecksum = PS_FirstPersonWire.Checksum(m_aBaseline);
            m_bHasChecksum = true;
        }

        return m_iBaselineChecksum;
    }

    // the baseline's matrices decoded, after the frame's fixed transforms; frames copy it, never change it
    PS_FirstPersonFrame GetBaselinePose()
    {
        if (!m_BaselinePose)
        {
            m_BaselinePose = new PS_FirstPersonFrame();
            for (int offset = 0, words = m_aBaseline.Count(); offset < words; offset += PS_FirstPersonWire.MATRIX_WORDS)
            {
                PS_FirstPersonWire.UnpackMatrix(m_aBaseline, offset, m_BaselinePose);
            }
        }

        return m_BaselinePose;
    }

    /*
        What the body is built from, on both machines: the character, or in a turret station the turret's
        branch with the character in it, up to the vehicle carrying it. Replicated turret aim is smoothed and
        late; from the stream it turns as the player turned it. The hull stays real (see
        PS_FirstPersonRecorder::Capture). A turret on nothing (a tripod) is all body.
    */
    static IEntity GetScene(ChimeraCharacter character)
    {
        TurretControllerComponent turretController = PS_FirstPersonSpectatorComponent.GetTurretController(character);
        if (!turretController)
            return character;

        IEntity branch = turretController.GetOwner();
        while (branch.GetParent() && !Vehicle.Cast(branch.GetParent()))
        {
            branch = branch.GetParent();
        }

        if (IsUnder(character, branch))
            return branch;

        return character;
    }

    static bool IsUnder(IEntity entity, IEntity ancestor)
    {
        for (IEntity parent = entity.GetParent(); parent; parent = parent.GetParent())
        {
            if (parent == ancestor)
                return true;
        }

        return false;
    }

    // node 0 is the character itself, posed from the frame header. Dropped nodes keep theirs.
    int GetStreamedMatrixCount()
    {
        int count = m_aNodes.Count() - 1;
        foreach (int boneCount : m_aBoneCounts)
        {
            count += boneCount;
        }

        return count;
    }

    // index into a decoded frame
    int GetNodeMatrixIndex(int node)
    {
        return PS_FirstPersonWire.FRAME_FIXED + m_aNodes[node].m_iMatrix;
    }

    int GetBoneMatrixIndex(int skeleton, int bone)
    {
        return PS_FirstPersonWire.FRAME_FIXED + m_aFirstMatrix[skeleton] + bone;
    }

    /*
        The watched character's own face isn't streamed: its watcher looks out from inside the head, which is
        faded anyway. The face is everything between Head and RightArm in the body's bone order - ~110 bones,
        over half of what changes in a frame. Sender and watcher both cut the body's names with this.
    */
    static void DropFaceBones(notnull array<string> names)
    {
        int head = names.Find("Head");
        int arm = names.Find("RightArm");
        if (head < 0 || arm <= head)
            return;

        for (int i = arm - 1; i > head; i--)
        {
            names.RemoveOrdered(i);
        }
    }

    // the order matters: the same names in another order would pose the wrong bones
    static int HashBones(notnull array<string> names)
    {
        int hash = names.Count();
        foreach (string name : names)
        {
            hash = hash * 31 + name.Hash();
        }

        return hash;
    }

    /*
        A full schema's matrices: the nodes' own transforms in node order, then every skeleton's bones. A
        delta only ever adds after them (ApplyDelta), so nothing already streamed moves.
    */
    void AssignSlots()
    {
        int slot = 0;
        foreach (int n, PS_FirstPersonNode node : m_aNodes)
        {
            if (n == 0)
            {
                node.m_iMatrix = -1;
                continue;
            }

            node.m_iMatrix = slot;
            slot++;
        }

        m_aFirstMatrix.Clear();
        foreach (int boneCount : m_aBoneCounts)
        {
            m_aFirstMatrix.Insert(slot);
            slot += boneCount;
        }
    }

    PS_FirstPersonSchema CloneSchema()
    {
        PS_FirstPersonSchema copy = new PS_FirstPersonSchema();
        foreach (PS_FirstPersonNode node : m_aNodes)
        {
            copy.m_aNodes.Insert(node.CloneNode());
        }

        copy.m_aBoneCounts.Copy(m_aBoneCounts);
        copy.m_aBoneHashes.Copy(m_aBoneHashes);
        copy.m_aModelSpace.Copy(m_aModelSpace);
        copy.m_aFirstMatrix.Copy(m_aFirstMatrix);
        copy.m_aBaseline.Copy(m_aBaseline);
        copy.m_iLineage = m_iLineage;
        copy.m_iDeltas = m_iDeltas;
        copy.m_iRemovedNodes = m_iRemovedNodes;
        return copy;
    }

    /*
        Flattened in one fixed order - per node its parent, skeleton and role with its mesh, pivot and
        remap; per skeleton its space, bone count and checksum; then the baseline. Then cut into pieces of
        about SCHEMA_PART_BYTES, which Assemble joins back in order.
    */
    bool Split(int epoch, notnull array<ref PS_FirstPersonSchemaPart> parts)
    {
        array<int> ints = {};
        array<string> strings = {};

        ints.Insert(m_aNodes.Count());
        foreach (PS_FirstPersonNode node : m_aNodes)
        {
            ints.Insert(node.m_iParent);
            ints.Insert(node.m_iSkeleton);
            ints.Insert(node.m_iRole);
            strings.Insert(node.m_Mesh);
            strings.Insert(node.m_sPivot);
            strings.Insert(node.m_sRemap);
        }

        ints.Insert(m_aBoneCounts.Count());
        foreach (int s, int boneCount : m_aBoneCounts)
        {
            if (m_aModelSpace[s])
                ints.Insert(1);
            else
                ints.Insert(0);

            ints.Insert(boneCount);
            ints.Insert(m_aBoneHashes[s]);
        }

        ints.Insert(m_aBaseline.Count());
        ints.InsertAll(m_aBaseline);

        return PS_FirstPersonSchemaPart.Cut(ints, strings, epoch, -1, parts);
    }

    // relayed from another client, so nothing in it is trusted - only .xob meshes are ever loaded from it
    protected static bool IsValidNode(PS_FirstPersonNode node)
    {
        if (node.m_iRole < PS_FirstPersonNode.ROLE_PLAIN || node.m_iRole > PS_FirstPersonNode.ROLE_COLLIMATOR)
            return false;

        if (!node.m_Mesh.IsEmpty() && !node.m_Mesh.EndsWith(".xob"))
            return false;

        // material overrides only, nothing else that SetObject's options would take
        return node.m_sRemap.Length() <= MAX_REMAP_LENGTH && (node.m_sRemap.IsEmpty() || node.m_sRemap.StartsWith("$remap '"));
    }

    // a full schema, joined from its parts (PS_FirstPersonSchemaPart::Join)
    bool Assemble(notnull array<int> ints, notnull array<string> strings)
    {
        int intCount = ints.Count();
        int stringCount = strings.Count();
        int i, s;
        if (intCount < 1)
            return false;

        int nodeCount = ints[i++];
        if (nodeCount < 1 || nodeCount > PS_FirstPersonWire.MAX_NODES || i + nodeCount * 3 > intCount || nodeCount * 3 > stringCount)
            return false;

        for (int n = 0; n < nodeCount; n++)
        {
            PS_FirstPersonNode node = new PS_FirstPersonNode();
            node.m_iParent = ints[i++];
            node.m_iSkeleton = ints[i++];
            node.m_iRole = ints[i++];
            node.m_Mesh = strings[s++];
            node.m_sPivot = strings[s++];
            node.m_sRemap = strings[s++];

            bool isRoot = n == 0;
            if (isRoot != (node.m_iParent == -1) || (!isRoot && node.m_iParent < 0) || node.m_iParent >= n || node.m_iSkeleton < -1)
                return false;

            if (!IsValidNode(node))
                return false;

            m_aNodes.Insert(node);
        }

        if (i >= intCount)
            return false;

        int skeletonCount = ints[i++];
        if (skeletonCount < 1 || skeletonCount > PS_FirstPersonWire.MAX_MATRICES || i + skeletonCount * 3 > intCount)
            return false;

        for (int k = 0; k < skeletonCount; k++)
        {
            int space = ints[i++];
            int boneCount = ints[i++];
            int boneHash = ints[i++];
            if (boneCount < 0 || boneCount > PS_FirstPersonWire.MAX_MATRICES)
                return false;

            m_aBoneCounts.Insert(boneCount);
            m_aBoneHashes.Insert(boneHash);
            m_aModelSpace.Insert(space != 0);
        }

        if (i >= intCount || s != stringCount)
            return false;

        int baselineCount = ints[i++];
        if (baselineCount != intCount - i)
            return false;

        for (int w = 0; w < baselineCount; w++)
        {
            m_aBaseline.Insert(ints[i++]);
        }

        foreach (PS_FirstPersonNode checkedNode : m_aNodes)
        {
            if (checkedNode.m_iSkeleton >= m_aBoneCounts.Count())
                return false;
        }

        AssignSlots();
        return IsConsistent();
    }

    /*
        A delta, from the sender's schema to its next (PS_FirstPersonRecorder::Update). Operations in order:
            OP_REMOVE    node
            OP_NODE      index, parent, skeleton, role, and when appended its baseline, 7 words;
                         strings: mesh, pivot, remap
            OP_REVIVE    index, parent, skeleton, role; strings: pivot - a dropped node's index for the
                         same mesh and materials, which are not sent again
            OP_SKELETON  space, bone count, checksum, then its bones' baseline, 7 words each
            OP_MOVE      node, parent; strings: pivot
        A node is added at the end, or at a dropped node's index (the sender reuses one only for the same
        mesh), taking over its matrix. A moved node keeps its index, and baselines never change, so nothing
        already there moves and frames keep their layout. The sender runs its own deltas through here too, so
        both ends number everything the same. Checked like a full schema.
    */
    bool ApplyDelta(notnull array<int> ints, notnull array<string> strings)
    {
        int intCount = ints.Count();
        int stringCount = strings.Count();
        int i, s;
        while (i < intCount)
        {
            int op = ints[i++];
            if (op == OP_REMOVE)
            {
                if (i >= intCount)
                    return false;

                int removed = ints[i++];
                if (removed < 1 || removed >= m_aNodes.Count() || m_aNodes[removed].m_bRemoved)
                    return false;

                m_aNodes[removed].m_bRemoved = true;
                m_iRemovedNodes++;
                continue;
            }

            if (op == OP_MOVE)
            {
                if (i + 2 > intCount || s >= stringCount)
                    return false;

                int moved = ints[i++];
                int newParent = ints[i++];
                if (moved < 1 || moved >= m_aNodes.Count() || m_aNodes[moved].m_bRemoved || newParent < 0 || newParent >= m_aNodes.Count())
                    return false;

                m_aNodes[moved].m_iParent = newParent;
                m_aNodes[moved].m_sPivot = strings[s++];
                continue;
            }

            int matrices = GetStreamedMatrixCount();
            if (op == OP_SKELETON)
            {
                if (i + 3 > intCount)
                    return false;

                int space = ints[i++];
                int boneCount = ints[i++];
                int boneHash = ints[i++];
                if (boneCount < 0 || boneCount > PS_FirstPersonWire.MAX_MATRICES || matrices + boneCount > PS_FirstPersonWire.MAX_MATRICES || i + boneCount * PS_FirstPersonWire.MATRIX_WORDS > intCount)
                    return false;

                m_aFirstMatrix.Insert(matrices);
                m_aBoneCounts.Insert(boneCount);
                m_aBoneHashes.Insert(boneHash);
                m_aModelSpace.Insert(space != 0);
                for (int w = 0, words = boneCount * PS_FirstPersonWire.MATRIX_WORDS; w < words; w++)
                {
                    m_aBaseline.Insert(ints[i++]);
                }

                continue;
            }

            if ((op != OP_NODE && op != OP_REVIVE) || i + 4 > intCount)
                return false;

            int index = ints[i++];
            PS_FirstPersonNode node = new PS_FirstPersonNode();
            node.m_iParent = ints[i++];
            node.m_iSkeleton = ints[i++];
            node.m_iRole = ints[i++];

            int nodeCount = m_aNodes.Count();
            if (index < 1 || index > nodeCount || node.m_iParent < 0 || node.m_iParent >= nodeCount)
                return false;

            // the same mesh back at a dropped index (PS_FirstPersonRecorder::TakeVacant): not sent again
            if (op == OP_REVIVE)
            {
                if (index >= nodeCount)
                    return false;

                PS_FirstPersonNode revived = m_aNodes[index];
                if (s + 1 > stringCount || !revived.m_bRemoved || revived.m_iRole != node.m_iRole)
                    return false;

                node.m_Mesh = revived.m_Mesh;
                node.m_sRemap = revived.m_sRemap;
                node.m_sPivot = strings[s++];
            }
            else
            {
                if (s + 3 > stringCount)
                    return false;

                node.m_Mesh = strings[s++];
                node.m_sPivot = strings[s++];
                node.m_sRemap = strings[s++];
            }

            if (node.m_iSkeleton < -1 || node.m_iSkeleton >= m_aBoneCounts.Count() || !IsValidNode(node))
                return false;

            if (index < nodeCount)
            {
                PS_FirstPersonNode dropped = m_aNodes[index];
                if (!dropped.m_bRemoved)
                    return false;

                node.m_iMatrix = dropped.m_iMatrix;
                m_aNodes[index] = node;
                m_iRemovedNodes--;
                continue;
            }

            if (nodeCount >= PS_FirstPersonWire.MAX_NODES || matrices >= PS_FirstPersonWire.MAX_MATRICES || i + PS_FirstPersonWire.MATRIX_WORDS > intCount)
                return false;

            node.m_iMatrix = matrices;
            m_aNodes.Insert(node);
            for (int k = 0; k < PS_FirstPersonWire.MATRIX_WORDS; k++)
            {
                m_aBaseline.Insert(ints[i++]);
            }
        }

        if (s != stringCount)
            return false;

        m_iDeltas++;
        return IsConsistent();
    }

    /*
        Every node still there hangs, through nodes still there, on the character - no loops, which moves
        could make - and the baseline covers every matrix.
    */
    protected bool IsConsistent()
    {
        int nodeCount = m_aNodes.Count();
        foreach (int n, PS_FirstPersonNode node : m_aNodes)
        {
            if (n == 0 || node.m_bRemoved)
                continue;

            int up = node.m_iParent;
            int steps = 0;
            while (up > 0 && steps < nodeCount)
            {
                if (m_aNodes[up].m_bRemoved)
                    return false;

                up = m_aNodes[up].m_iParent;
                steps++;
            }

            if (up != 0)
                return false;
        }

        int matrices = GetStreamedMatrixCount();
        return matrices <= PS_FirstPersonWire.MAX_MATRICES && m_aBaseline.Count() == matrices * PS_FirstPersonWire.MATRIX_WORDS;
    }
}

class PS_FirstPersonFrame
{
    int m_iTime;                            // sender's world time, ms
    int m_iEpoch;                           // the schema it was made on, see PS_FirstPersonStream::KeepFrames
    int m_iAnchor;                          // node owning the sights, which the eye is against; 0 for the character
    bool m_bHosted;                         // the root is local to a real entity, see PackHeader
    bool m_bTurretScene;                    // the body is a turret station's branch, see PackHeader
    int m_iFlags;                           // the sender's PS_EFirstPersonStateFlags
    float m_fFov;
    float m_fNearPlane;
    ref array<int> m_aVisible = {};
    ref array<float> m_aQuats = {};         // four per matrix
    ref array<vector> m_aPositions = {};
    ref array<float> m_aScales = {};
    int m_iOpticKind;
    int m_iSightNode = -1;
    ref array<float> m_aOptic = {};

    static const int VISIBLE_BITS = 31;     // the sign bit is left alone

    static int GetVisibleWordCount(int nodeCount)
    {
        return (nodeCount + VISIBLE_BITS - 1) / VISIBLE_BITS;
    }

    bool IsVisible(int node)
    {
        int word = node / VISIBLE_BITS;
        if (word >= m_aVisible.Count())
            return true;

        return (m_aVisible[word] & (1 << (node % VISIBLE_BITS))) != 0;
    }
}

/*
    What a sight shows is worked out by components on the real entities from where the eye is against
    the sight. On the watcher the real entities are a frame off the body, so the result would wobble -
    the sender's own final numbers are streamed instead, read in the same frame as the pose.

        COLLIMATOR  u, v, uScale, vScale, housing alpha-test, emissive LV, brightness multiplier
        PIP         PiP FOV, PiP camera against the sight (position, quaternion), 14 scope material values
        OVERLAY     the 2D overlay's widget layout, normalised by screen height, see PS_M_SCR_2DOpticsDisplay
*/
class PS_FirstPersonOptic
{
    static const int NONE = 0;
    static const int COLLIMATOR = 1;
    static const int PIP = 2;
    static const int OVERLAY = 3;

    static const int COLLIMATOR_UV_VALUES = 4;
    static const int COLLIMATOR_VALUES = 7;
    static const int PIP_MATERIAL_VALUES = 14;
    static const int PIP_VALUES = 8 + PIP_MATERIAL_VALUES;
    static const int OVERLAY_VALUES = 13;

    int m_iKind;
    IEntity m_Sight;                    // sender only: the entity that owns the sights
    ref array<float> m_aValues = {};

    static int GetValueCount(int kind)
    {
        switch (kind)
        {
            case COLLIMATOR: return COLLIMATOR_VALUES;
            case PIP: return PIP_VALUES;
            case OVERLAY: return OVERLAY_VALUES;
        }

        return 0;
    }

    void Reset()
    {
        m_iKind = NONE;
        m_Sight = null;
        m_aValues.Clear();
    }

    /*
        Blended like the pose, except across a change of optic state (a zoom step, the overlay coming up),
        where the older one is held until the newer takes over.
    */
    static void Blend(notnull PS_FirstPersonFrame a, notnull PS_FirstPersonFrame b, float t, out int kind, out int sightNode, notnull array<float> values)
    {
        values.Clear();
        PS_FirstPersonFrame current = a;
        if (t >= 1)
            current = b;

        kind = current.m_iOpticKind;
        sightNode = current.m_iSightNode;

        bool canBlend = a.m_iOpticKind == b.m_iOpticKind && a.m_iSightNode == b.m_iSightNode && a.m_aOptic.Count() == b.m_aOptic.Count();

        // the PiP camera rotation is a quaternion: q and -q are the same turn, blend the short way round
        float quatSign = 1;
        if (canBlend && kind == PIP)
        {
            float dot = 0;
            for (int q = 4; q < 8; q++)
                dot += a.m_aOptic[q] * b.m_aOptic[q];

            if (dot < 0)
                quatSign = -1;
        }

        for (int i = 0, count = current.m_aOptic.Count(); i < count; i++)
        {
            if (!canBlend)
            {
                values.Insert(current.m_aOptic[i]);
                continue;
            }

            float target = b.m_aOptic[i];
            if (kind == PIP && i >= 4 && i < 8)
                target *= quatSign;

            values.Insert(Math.Lerp(a.m_aOptic[i], target, t));
        }

        // the cover is on or off, never half way
        if (kind == OVERLAY && canBlend)
            values[12] = current.m_aOptic[12];
    }

    // the PiP camera against the sight, out of a PIP value list
    static void GetPipTransform(notnull array<float> values, out vector tm[4])
    {
        float q[4] = { values[4], values[5], values[6], values[7] };
        Math3D.QuatNormalize(q);
        Math3D.QuatToMatrix(q, tm);
        tm[3] = Vector(values[1], values[2], values[3]);
    }

    static void AddPipTransform(vector tm[4], notnull array<float> values)
    {
        float q[4];
        Math3D.MatrixToQuat(tm, q);
        Math3D.QuatNormalize(q);

        values.Insert(tm[3][0]);
        values.Insert(tm[3][1]);
        values.Insert(tm[3][2]);
        for (int i = 0; i < 4; i++)
            values.Insert(q[i]);
    }
}
