using UnityEngine;

namespace SSCVIS
{
	public class Animation3D
	{
		public class AnimInfo
		{
			public AnimationClip clip;
			public int length;
			public int impactAt;
			public int rate;

			public void SetClip(AnimationClip source, float fSpeedScale = 1f)
			{
				SetClip(source, 0, fSpeedScale);
			}

			public void SetClip(AnimationClip source, int ballhit = 0, float fSpeedScale = 1f)
			{
				clip = source;
				if (source != null)
				{
					rate = Mathf.Max(1, Mathf.RoundToInt(source.frameRate * fSpeedScale));
					length = Mathf.Max(1, Mathf.RoundToInt(source.length * rate));
				}
				impactAt = ballhit;
			}
		}

		public enum EAnimation3D
		{
			STAND = 0,
			GSTAND = 1,
			RUN = 2,
			GRUN = 3,
			SLIDE = 4,
			FALL = 5,
			JUMPHEAD = 6,
			DIVEHEAD = 7,
			THROW = 8,
			GDIVELS = 9,
			GDIVELF = 10,
			GDIVEC = 11,
			GDIVERS = 12,
			GDIVERF = 13,
			A3D_VOLLEY = 14,
			A3D_VOLLEY2 = 15,
			A3D_KICK = 16,
			A3D_KICKL = 17,
			A3D_CHESTC = 18,
			A3D_CONTROLLOW = 19,
			A3D_PASS_0 = 20,
			A3D_PASS_1 = 21,
			A3D_PASS_2 = 22,
			A3D_PASS_3 = 23,
			A3D_PASS_4 = 24,
			A3D_PASS_5 = 25,
			A3D_PASS_6 = 26,
			A3D_PASS_7 = 27,
			A3D_STRUN_0 = 28,
			A3D_STRUN_1 = 29,
			A3D_STRUN_2 = 30,
			A3D_STRUN_3 = 31,
			A3D_STRUN_4 = 32,
			A3D_STRUN_5 = 33,
			A3D_STRUN_6 = 34,
			A3D_STRUN_7 = 35,
			A3D_HEADER_0 = 36,
			A3D_HEADER_1 = 37,
			A3D_HEADER_2 = 38,
			A3D_HEADER_3 = 39,
			A3D_HEADER_4 = 40,
			A3D_HEADER_5 = 41,
			A3D_HEADER_6 = 42,
			A3D_HEADER_7 = 43,
			A3D_GDIVECL = 44,
			A3D_GDIVECR = 45,
			A3D_CELEBRATE_0 = 46,
			A3D_CELEBRATE_1 = 47,
			A3D_CELEBRATE_2 = 48,
			A3D_CELEBRATE_R = 49,
			A3D_CELEBRATE_R2 = 50,
			A3D_CELEBRATE_R3 = 51,
			ANIMCOUNT = 52
		}

		public static AnimInfo[] animDB;
		public static EAnimation3D[] flippedAnims = new EAnimation3D[0];

		public void UnloadAnimations()
		{
			animDB = null;
		}

		public void LoadAnimations()
		{
			if (animDB != null && animDB.Length == (int)EAnimation3D.ANIMCOUNT)
				return;
			animDB = new AnimInfo[(int)EAnimation3D.ANIMCOUNT];
			for (int i = 0; i < animDB.Length; i++)
			{
				animDB[i] = new AnimInfo();
				AnimationClip clip = LoadClip(i);
				if (clip != null)
					animDB[i].SetClip(clip, 1f);
			}
		}

		public AnimationClip LoadClip(int index)
		{
			return LoadClip(index.ToString("X3"));
		}

		public AnimationClip LoadClip(string index)
		{
			if (string.IsNullOrEmpty(index))
				return null;
			AnimationClip clip = Resources.Load<AnimationClip>("3dassets/anims/Anim" + index);
			if (clip == null)
				clip = Resources.Load<AnimationClip>("3dassets/anims/Anim" + index.ToLowerInvariant());
			return clip;
		}
	}
}
