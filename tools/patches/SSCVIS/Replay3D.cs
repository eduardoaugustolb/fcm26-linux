using UnityEngine;

namespace SSCVIS
{
	public class Replay3D
	{
		public struct TR3DBall { public Vector3 vPos; }
		public struct TR3DBallDelta { public Vector3 vPosDelta; }
		public struct TR3DPlayer { public Vector3 vPos; public byte uAnimID; public ushort uProgress; public short iFacing; }
		public struct TR3DPlayerDelta { public Vector3 vPosDelta; public byte uAnimID; public ushort uProgress; public short iFacing; }

		public class TR3DInit
		{
			public TR3DPlayer[] tPlayers = new TR3DPlayer[22];
			public TR3DBall tBall;
			public ushort iFlags;
		}

		public class TR3DDelta
		{
			public TR3DPlayerDelta[] tPlayers = new TR3DPlayerDelta[22];
			public TR3DBallDelta tBall;
			public ushort iFlags;
		}

		public struct TR3DBallCurrent { public Vector3 vPos; }
		public struct TR3DPlayerCurrent { public Vector3 vPos; public int iFacing; public int iAnimID; public float fProgress; }

		public class TR3DFrameCurrent
		{
			public TR3DPlayerCurrent[] tPlayers = new TR3DPlayerCurrent[22];
			public TR3DBallCurrent tBall;
			public ushort iFlags;

			public int GetDirToBall(int iP)
			{
				if (tPlayers == null || iP < 0 || iP >= tPlayers.Length) return 0;
				return SSCUtil.ANGFROMVEC(tBall.vPos - tPlayers[iP].vPos);
			}

			public int GetClosetPlayerToBall(bool attackersOnoly = false)
			{
				if (tPlayers == null) return 0;
				int best = 0;
				float bestSq = float.MaxValue;
				int limit = attackersOnoly ? Mathf.Min(11, tPlayers.Length) : tPlayers.Length;
				for (int i = 0; i < limit; i++)
				{
					float d = (tPlayers[i].vPos - tBall.vPos).sqrMagnitude;
					if (d < bestSq) { bestSq = d; best = i; }
				}
				return best;
			}
		}

		private const float decmp = 1f / 64f;
		public TR3DInit init = new TR3DInit();
		public TR3DFrameCurrent current = new TR3DFrameCurrent();
		public TR3DDelta[] frames = new TR3DDelta[0];
		public int iFrameCount;
		public int iKeyPlayerID;
		public int iSecondaryPlayerID;
		public int iCurentFrame;
		public float focusTeamAttackDir = 1f;
		public int[] smallestPlayerDistsToBall = new int[22];

		public int[] GetPlayersClosestDistToBall() => smallestPlayerDistsToBall;

		public void SetCurrent(int iFrame)
		{
			if (init == null) return;
			current = new TR3DFrameCurrent();
			current.tBall.vPos = init.tBall.vPos;
			current.iFlags = init.iFlags;
			for (int i = 0; i < 22 && i < init.tPlayers.Length; i++)
			{
				current.tPlayers[i] = new TR3DPlayerCurrent
				{
					vPos = init.tPlayers[i].vPos,
					iFacing = init.tPlayers[i].iFacing,
					iAnimID = init.tPlayers[i].uAnimID,
					fProgress = init.tPlayers[i].uProgress / 65535f
				};
			}
			iCurentFrame = 0;
			int target = Mathf.Clamp(iFrame, 0, iFrameCount);
			for (int f = 0; f < target; f++)
				AccumulateFrame(f);
			iCurentFrame = target;
		}

		public void AccumulateFrame(int iF)
		{
			if (frames == null || iF < 0 || iF >= frames.Length || frames[iF] == null) return;
			TR3DDelta d = frames[iF];
			current.tBall.vPos += d.tBall.vPosDelta;
			current.iFlags = d.iFlags;
			for (int i = 0; i < 22 && i < d.tPlayers.Length; i++)
			{
				current.tPlayers[i].vPos += d.tPlayers[i].vPosDelta;
				current.tPlayers[i].iFacing = d.tPlayers[i].iFacing;
				current.tPlayers[i].iAnimID = d.tPlayers[i].uAnimID;
				current.tPlayers[i].fProgress = d.tPlayers[i].uProgress / 65535f;
			}
		}

		public void SubtractFrame(int iF)
		{
			if (frames == null || iF < 0 || iF >= frames.Length || frames[iF] == null) return;
			TR3DDelta d = frames[iF];
			current.tBall.vPos -= d.tBall.vPosDelta;
			for (int i = 0; i < 22 && i < d.tPlayers.Length; i++)
				current.tPlayers[i].vPos -= d.tPlayers[i].vPosDelta;
		}

		public void ProgressTo(float fPos)
		{
			int target = Mathf.Clamp(Mathf.FloorToInt(fPos), 0, iFrameCount);
			while (iCurentFrame < target)
			{
				AccumulateFrame(iCurentFrame);
				iCurentFrame++;
			}
		}

		public void RewindTo(float fPos)
		{
			int target = Mathf.Clamp(Mathf.FloorToInt(fPos), 0, iFrameCount);
			while (iCurentFrame > target)
			{
				iCurentFrame--;
				SubtractFrame(iCurentFrame);
			}
		}

		public TR3DDelta GetNextDelta(float fProgress)
		{
			int idx = Mathf.FloorToInt(fProgress);
			if (frames == null || idx < 0 || idx >= frames.Length) return null;
			return frames[idx];
		}

		private void _PatchControl(int i, int iP) { }
		private void _PatchKick(int i, int iP, int iAnim, short oface, short ballDir, bool dirTend) { }
		private void _PatchDiveAnims() { }
		private void _PatchKickAnims() { }
		private void SetStrafeRuns() { }

		public static Replay3D Load(string sFilename, bool bXFlip, bool bZFlip)
		{
			return null;
		}
	}
}
