using UnityEngine;

namespace SSCVIS
{
	public class SSCUtil
	{
		public static void Log(string msg)
		{
		}

		public static short ANGMIRROR(short dir) => (short)(-dir);

		public static short ANGREVERSE(short dir) => (short)(dir + 32768);

		public static float YARDS(float f) => f * 3f;

		public static int ANGDIFF(int iDest, int iStart)
		{
			int diff = (iDest - iStart) & 0xFFFF;
			if (diff > 32768) diff -= 65536;
			return diff;
		}

		public static int ANGDIFF8(int iDest, int iStart)
		{
			int diff = (iDest - iStart) & 7;
			return diff > 4 ? diff - 8 : diff;
		}

		public static int ABSANGDIFF(int iDest, int iStart)
		{
			int d = ANGDIFF(iDest, iStart);
			return d < 0 ? -d : d;
		}

		public static int ANGTEND(int iDest, int iStart, int max)
		{
			int d = ANGDIFF(iDest, iStart);
			if (d > max) d = max;
			else if (d < -max) d = -max;
			return (iStart + d) & 0xFFFF;
		}

		public static int ANGTEND(int iDest, int iStart, float rate)
		{
			int d = ANGDIFF(iDest, iStart);
			return (iStart + Mathf.RoundToInt(d * Mathf.Clamp01(rate))) & 0xFFFF;
		}

		public static int ANGFROMVEC(Vector3 v)
		{
			return (int)(Mathf.Atan2(v.x, v.z) * (65536f / (Mathf.PI * 2f))) & 0xFFFF;
		}
	}
}
