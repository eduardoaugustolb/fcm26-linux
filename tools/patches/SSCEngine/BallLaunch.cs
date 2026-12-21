using UnityEngine;

namespace SSCEngine
{
	public class BallLaunch
	{
		public static void BALL_LaunchTo2(SSCBall pBall, Vector3 vTarget, float fSpeed)
		{
			if (pBall == null || pBall.pBallPhys == null) return;
			Vector3 delta = vTarget - pBall.pBallPhys.vPosition;
			float distXZ = Mathf.Sqrt(delta.x * delta.x + delta.z * delta.z);
			if (distXZ <= 0.001f)
			{
				pBall.pBallPhys.vVelocity = new Vector3(0f, fSpeed, 0f);
				pBall.pBallPhys.fSpeed = fSpeed;
				pBall.pBallPhys.fSpeedXZ = 0f;
				return;
			}
			float time = Mathf.Max(0.25f, distXZ / Mathf.Max(0.1f, fSpeed));
			float g = 9.81f * 0.054680664f * 0.016666668f;
			float vy = (delta.y + 0.5f * g * time * time) / time;
			pBall.pBallPhys.vVelocity = new Vector3(delta.x / time, vy, delta.z / time);
			pBall.pBallPhys.fSpeedXZ = distXZ / time;
			pBall.pBallPhys.fSpeed = pBall.pBallPhys.vVelocity.magnitude;
		}

		public static void BALL_LaunchTo(SSCBall pBall, Vector3 vTarget, float fSpeed)
		{
			BALL_LaunchTo2(pBall, vTarget, fSpeed);
		}

		public static int ShotLookUp_Iterate(float fSpin, float fHeight, float fPower, float fdir, ref float pfSpeedVert, int iLaunchAng2)
		{
			pfSpeedVert = Mathf.Clamp(fPower * 0.25f + fHeight * 0.08f, 0.05f, 1.5f);
			return iLaunchAng2;
		}
	}
}
