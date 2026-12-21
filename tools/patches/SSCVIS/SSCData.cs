using UnityEngine;

namespace SSCVIS
{
	public class SSCData
	{
		public enum HighlightEvents
		{
			CROWD_CHEER = 1,
			CROWD_OOH = 2,
			GOAL_ANIM = 4,
			RESET_BALLTRAIL = 8,
			SFX_BALL = 0x10,
			SFX_NET = 0x20,
			SFX_POST = 0x40,
			CROWD_ANGRY = 0x80,
			FLAG_UP = 0x100,
			INTENTPASS = 0x200,
			WHISTLE = 0x400,
			SFX_BALLQUIET = 0x800,
			CELEBRATION = 0x1000,
			CONTROL = 0x2000,
			TACKLE = 0x4000,
			_15 = 0x8000
		}

		public enum EPitch
		{
			Squares = 0,
			Lines = 1,
			Circles = 2,
			Count = 3
		}

		public enum EWeather
		{
			Fine = 0,
			Rain = 1,
			Snow = 2
		}

		public enum ETeam
		{
			HOME = 0,
			AWAY = 1
		}

		public enum EEnd
		{
			NORTH = 0,
			SOUTH = 1
		}

		public enum EKitColours3D
		{
			Primary = 0,
			Secondary = 1,
			Shorts = 2,
			Count = 3
		}

		public static float defaultCameraFoV = 35f;
		public static int iSSCVisualLayer = 0;
		public static float fCelebrationLength = 3.2f;
		public static bool bPlayerBlobShadows = true;
		public static bool bPlayerFlatGeoShadows = false;
		public static bool bDeviceIsGLES2 = false;

		private static string[] sPitchNames = new string[]
		{
			"ssc/SQUARES",
			"ssc/HORIZ",
			"ssc/CIRCLES"
		};

		private static Vector3[] vCelebrate = new Vector3[]
		{
			new Vector3(0f, 0f, 0f),
			new Vector3(4f, 0f, 6f),
			new Vector3(10f, 0f, 8f)
		};

		private static Vector3[] vCelebrate2 = new Vector3[]
		{
			new Vector3(0f, 0f, 0f),
			new Vector3(-5f, 0f, 7f),
			new Vector3(-12f, 0f, 4f)
		};

		private static Vector3[] vCelebrate3 = new Vector3[]
		{
			new Vector3(0f, 0f, 0f),
			new Vector3(0f, 0f, 9f),
			new Vector3(6f, 0f, 12f)
		};

		private static Vector3[][] vCelebrateTab = new Vector3[][]
		{
			vCelebrate,
			vCelebrate2,
			vCelebrate3
		};

		public static Vector3[] vCelebrateOffsets = new Vector3[]
		{
			new Vector3(-2.5f, 0f, -2.5f),
			new Vector3(2.5f, 0f, -2.5f),
			new Vector3(-4f, 0f, -5f),
			new Vector3(4f, 0f, -5f)
		};

		public static string PitchFilename(EPitch p)
		{
			int idx = (int)p;
			if (idx < 0 || idx >= sPitchNames.Length)
				idx = 0;
			return sPitchNames[idx];
		}

		public static Vector3[] GetCelebrationPath(int i)
		{
			if (vCelebrateTab == null || vCelebrateTab.Length == 0)
				return vCelebrate;
			int idx = Mathf.Abs(i) % vCelebrateTab.Length;
			return vCelebrateTab[idx];
		}
	}
}
