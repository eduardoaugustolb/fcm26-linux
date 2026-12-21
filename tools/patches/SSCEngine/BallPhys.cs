using System;
using UnityEngine;

namespace SSCEngine
{
	public class BallPhys
	{
		public Vector3 vPosition;
		public Vector3 vVelocity;
		public Vector3 vVelPrevious;
		public Vector3 vSpinAxis;
		public Quaternion qAngVel;
		public Quaternion qOrientation;
		public float fSpin;
		public float fSpeed;
		public float fSpeedXZ;
		public bool iBounced;
		public int iBounces;
		public int iHeading;

		public const float XMATH_PI = (float)Math.PI;
		public const float XMATH_PI_2 = (float)Math.PI * 2f;
		public const float XMATH_HALF_PI = (float)Math.PI / 2f;
		public const float fSurfaceFriction = 0.80783f;
		public const float fSurfaceBounce = 0.7f;

		public static float MPHtoFPF(float a) => a * 0.024444444f;
		public static float FPFtoMPH(float a) => a * 40.909088f;
		public static float FPFtoMPS(float a) => a * 18.288f;
		public static float MPStoFPF(float a) => a * 0.054680664f;

		public BallPhys(BallPhys from)
		{
			Copy(from);
		}

		public BallPhys()
		{
			Reset();
		}

		public void Copy(BallPhys src)
		{
			if (src == null) return;
			vPosition = src.vPosition;
			vVelocity = src.vVelocity;
			vVelPrevious = src.vVelPrevious;
			vSpinAxis = src.vSpinAxis;
			qAngVel = src.qAngVel;
			qOrientation = src.qOrientation;
			fSpin = src.fSpin;
			fSpeed = src.fSpeed;
			fSpeedXZ = src.fSpeedXZ;
			iBounced = src.iBounced;
			iBounces = src.iBounces;
			iHeading = src.iHeading;
		}

		public void Reset()
		{
			vPosition = Vector3.zero;
			vVelocity = Vector3.zero;
			vVelPrevious = Vector3.zero;
			vSpinAxis = Vector3.up;
			qAngVel = Quaternion.identity;
			qOrientation = Quaternion.identity;
			fSpin = 0f;
			fSpeed = 0f;
			fSpeedXZ = 0f;
			iBounced = false;
			iBounces = 0;
			iHeading = 0;
		}

		public void SetPosition(Vector3 pos)
		{
			vPosition = pos;
		}

		public void Ball2_Bounce()
		{
			if (vVelocity.y < -0.04374453f)
			{
				iBounces = 1;
			}
			else
			{
				iBounces++;
				if (iBounces > 1)
				{
					fSpin = 0f;
					vVelocity.x *= 0.9792f;
					vVelocity.y *= 0.9792f;
					vVelocity.z *= 0.9792f;
					vVelocity.y *= -fSurfaceBounce;
					vPosition.y = 0f;
					return;
				}
			}
			float scale = fSurfaceFriction + fSpin * 0.00004f;
			vVelocity.x *= scale;
			vVelocity.z *= scale;
			vVelocity.y *= -fSurfaceBounce;
			vPosition.y = 0f;
		}

		public void Update()
		{
			vVelPrevious = vVelocity;
			float cl = 0f;
			if (fSpeed > 0f)
			{
				Vector3 refCross = Vector3.Cross(Vector3.up, vVelocity);
				if (refCross.magnitude <= 0.1f)
					refCross = Vector3.Cross(vVelocity, Vector3.right);
				float spinRatio = ((fSpin / 60f) * XMATH_PI_2 * 0.2f) / (fSpeed * 18.288f);
				float mag = Mathf.Pow(Mathf.Abs(spinRatio), 0.25f);
				cl = mag * (spinRatio >= 0f ? 0.39f : -0.39f);
			}
			Vector3 magnusDir = vSpinAxis.sqrMagnitude > 0f ? Vector3.Cross(vSpinAxis, vVelocity).normalized : Vector3.zero;
			Vector3 vMps = vVelocity * 18.288f;
			Vector3 dir = vVelocity.sqrMagnitude > 1e-10f ? vVelocity.normalized : Vector3.zero;
			float vSq = (fSpeed * 18.288f) * (fSpeed * 18.288f);
			float cd = fSpeed > 1.2222222f ? -0.0072998577f : -0.013272469f;
			float drag = cd * vSq;
			float magnus = cl * 0.5f * 1.21f * 0.0375f * vSq;
			Vector3 force = new Vector3(0f, -4.27716f, 0f) + dir * drag + magnusDir * magnus;
			Vector3 acc = force * 2.2935781f;
			vMps += acc * 0.016666668f;
			vVelocity = vMps * 0.054680664f;
			vPosition += vVelocity;
			iBounced = false;
			if (vPosition.y <= 0f)
			{
				Ball2_Bounce();
				iBounced = true;
			}
			fSpeedXZ = Mathf.Sqrt(vVelocity.x * vVelocity.x + vVelocity.z * vVelocity.z);
			fSpeed = vVelocity.magnitude;
			if (fSpeed > 1e-5f)
			{
				Vector3 axis = Vector3.Cross(Vector3.up, vVelocity).normalized;
				if (axis.sqrMagnitude > 0.001f)
					qAngVel = Quaternion.AngleAxis(fSpeed * 45f, axis);
				qOrientation = qAngVel * qOrientation;
			}
		}

		public void SetSpinAxis(float zRot, float fspin)
		{
			fSpin = fspin;
			Vector3 flatDir = new Vector3(vVelocity.x, 0f, vVelocity.z);
			if (flatDir.sqrMagnitude > 1e-6f)
				flatDir.Normalize();
			else
				flatDir = Vector3.forward;
			Vector3 up = new Vector3(Mathf.Sin(zRot), Mathf.Cos(zRot), 0f);
			vSpinAxis = Quaternion.LookRotation(flatDir, Vector3.up) * up;
			vSpinAxis.Normalize();
		}
	}
}
