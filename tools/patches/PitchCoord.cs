public struct PitchCoord
{
	public byte x;

	public byte y;

	public PitchCoord(byte inX, byte inY)
	{
		// Decoded at 0x15abb30: strb r2,[r0,#1]; strb r1,[r0]
		// (the exported stub zeroed both fields, breaking every
		// SwitchPossession ball-location update in issue #19).
		x = inX;
		y = inY;
	}

	public int Distance(PitchCoord other)
	{
		// Decoded at 0x15abb3c (tail 0x15abbd0): ubfx/sub/rsbmi
		// absolute deltas, result = |dy| + (|dx| >> 1) via
		// `add r0, r1, r0, lsr #1`.
		int dx = other.x - x;
		if (dx < 0)
			dx = -dx;
		int dy = other.y - y;
		if (dy < 0)
			dy = -dy;
		return dy + (dx >> 1);
	}

	public int DistanceTrue(PitchCoord other)
	{
		// Decoded at 0x15abc00 (tail 0x15abc94): same absolute
		// deltas, result = |dx| + |dy| (`add r0, r1, r0`).
		int dx = other.x - x;
		if (dx < 0)
			dx = -dx;
		int dy = other.y - y;
		if (dy < 0)
			dy = -dy;
		return dx + dy;
	}
}
