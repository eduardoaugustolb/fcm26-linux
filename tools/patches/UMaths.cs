using System;
using UnityEngine;

public class UMaths
{
	public const float XMATH_PI_2 = (float)Math.PI * 2f;
	public const float XMATH_PI = (float)Math.PI;
	public const float XMATH_HALF_PI = (float)Math.PI / 2f;
	public const int DIRRANGE = 65536;
	public const int DIRHALF = 32768;
	public const int DIRQTR = 16384;
	public const int DIR8TH = 8192;
	public const int DIR16TH = 4096;
	public const int DIRMASK = 65535;

	private static int[] iRndSeed = new int[8] { 1, 2, 3, 4, 5, 6, 7, 8 };
	public static int[] iCallCount = new int[8];

	public static float YARDS(float f) => f * 3f;
	public static float YARDSSQR(float f) => f * f * 9f;

	public static int ANGDIFF(int iDest, int iStart)
	{
		int diff = (iDest - iStart) & DIRMASK;
		if (diff > DIRHALF) diff -= DIRRANGE;
		return diff;
	}

	public static int ABSANGDIFF(int iDest, int iStart) => Math.Abs(ANGDIFF(iDest, iStart));

	public static float ebVecCyclic(Vector3 pVec0, Vector3 pVec1) => pVec0.x * pVec1.z - pVec0.z * pVec1.x;
	public static float ebVecDot3(Vector3 pVec0, Vector3 pVec1) => pVec0.x * pVec1.x + pVec0.y * pVec1.y + pVec0.z * pVec1.z;
	public static float ebVecDotXZ(Vector3 pVec0, Vector3 pVec1) => pVec0.x * pVec1.x + pVec0.z * pVec1.z;

	public static float DistFromLine(Vector3 pPoint, Vector3 pLineS, Vector3 pLineDir)
	{
		float dx = pPoint.x - pLineS.x;
		float dz = pPoint.z - pLineS.z;
		float mag = Mathf.Sqrt(pLineDir.x * pLineDir.x + pLineDir.z * pLineDir.z);
		if (mag <= 1e-6f) return Mathf.Sqrt(dx * dx + dz * dz);
		return Mathf.Abs(dx * pLineDir.z - dz * pLineDir.x) / mag;
	}

	public static float DistAlongLine(Vector3 pPoint, Vector3 pLineS, Vector3 pLineDir)
	{
		float dx = pPoint.x - pLineS.x;
		float dz = pPoint.z - pLineS.z;
		float mag = Mathf.Sqrt(pLineDir.x * pLineDir.x + pLineDir.z * pLineDir.z);
		if (mag <= 1e-6f) return 0f;
		return (dx * pLineDir.x + dz * pLineDir.z) / mag;
	}

	public static void NearestPointOnLine(ref Vector3 pPoint, Vector3 pLineS, Vector3 pLineDir)
	{
		float lenSq = pLineDir.x * pLineDir.x + pLineDir.z * pLineDir.z;
		if (lenSq <= 1e-6f) { pPoint = pLineS; return; }
		float t = ((pPoint.x - pLineS.x) * pLineDir.x + (pPoint.z - pLineS.z) * pLineDir.z) / lenSq;
		pPoint.x = pLineS.x + pLineDir.x * t;
		pPoint.z = pLineS.z + pLineDir.z * t;
	}

	public static int VecToDir(Vector3 v) => RadToDir(Mathf.Atan2(v.x, v.z));

	public static Vector3 DirToVec(int iDir)
	{
		float r = DirToRad(iDir);
		return new Vector3(Mathf.Sin(r), 0f, Mathf.Cos(r));
	}

	public static Vector3 DirToVec(int iDir, float fScale)
	{
		float r = DirToRad(iDir);
		return new Vector3(Mathf.Sin(r) * fScale, 0f, Mathf.Cos(r) * fScale);
	}

	public static void VecRotate(ref Vector3 vDir, int iDir) => VecRotate(ref vDir, DirToRad(iDir));

	public static void VecRotate(ref Vector3 vDir, float fAng)
	{
		float c = Mathf.Cos(fAng);
		float s = Mathf.Sin(fAng);
		float x = vDir.x * c + vDir.z * s;
		float z = -vDir.x * s + vDir.z * c;
		vDir.x = x;
		vDir.z = z;
	}

	public static void VecRotateAround(ref Vector3 vDir, Vector3 vCenter, float fAng)
	{
		vDir -= vCenter;
		VecRotate(ref vDir, fAng);
		vDir += vCenter;
	}

	public static void Vec2Rotate(ref Vector2 vDir, float fAng)
	{
		float c = Mathf.Cos(fAng);
		float s = Mathf.Sin(fAng);
		float x = vDir.x * c - vDir.y * s;
		float y = vDir.x * s + vDir.y * c;
		vDir.x = x;
		vDir.y = y;
	}

	public static void Vec2Rotate(ref Vector2 vDir, int iDir) => Vec2Rotate(ref vDir, DirToRad(iDir));

	public static int D4096ToDir(int a) => a << 4;
	public static int DegToDir(float ang) => (int)(ang * (DIRRANGE / 360f)) & DIRMASK;
	public static float DirToRad(int iDir) => (float)(iDir & DIRMASK) * (XMATH_PI_2 / DIRRANGE);
	public static int RadToDir(float fRad) => (int)(fRad * (DIRRANGE / XMATH_PI_2)) & DIRMASK;
	public static int DirTo8(int iDir) => ((iDir + (DIR16TH)) & DIRMASK) >> 13;
	public static int DirTo16i(int iDir) => ((iDir + 2048) & DIRMASK) >> 12;

	public static int AngleDiff(int iTo, int iFrom) => ANGDIFF(iTo, iFrom);
	public static int AbsAngleDiff(int iTo, int iFrom) => ABSANGDIFF(iTo, iFrom);

	public static int AngleDiff8(int iTo, int iFrom)
	{
		int d = (iTo - iFrom) & 7;
		return d > 4 ? d - 8 : d;
	}

	public static int AbsAngleDiff8(int iTo, int iFrom) => Math.Abs(AngleDiff8(iTo, iFrom));

	public static float ClampedProportionBetween(float s, float e, float v)
	{
		float span = e - s;
		if (Mathf.Abs(span) <= 1e-6f) return 0f;
		return Mathf.Clamp01((v - s) / span);
	}

	public static void Constrain_PositionWithin(ref Vector3 vP, ref Vector3 vC, float fRange, float fRangeSet)
	{
		Vector3 d = vP - vC;
		d.y = 0f;
		float mag = d.magnitude;
		if (mag > fRange && mag > 1e-6f)
		{
			d *= fRangeSet / mag;
			vP.x = vC.x + d.x;
			vP.z = vC.z + d.z;
		}
	}

	public static bool Constrain_Position(ref Vector3 vP, ref Vector3 vC, float fRange, float fRangeSet)
	{
		Vector3 d = vP - vC;
		d.y = 0f;
		float mag = d.magnitude;
		if (mag > fRange && mag > 1e-6f)
		{
			d *= fRangeSet / mag;
			vP.x = vC.x + d.x;
			vP.z = vC.z + d.z;
			return true;
		}
		return false;
	}

	public static int Rand_GetSeed(int iSeed) => iRndSeed[iSeed & 7];
	public static void Rand_SetSeed(int iSeed, int iVal) => iRndSeed[iSeed & 7] = iVal;

	public static int Rand_Get(int iSeed)
	{
		int idx = iSeed & 7;
		iCallCount[idx]++;
		int next = iRndSeed[idx] * 1103515245 + 12345;
		iRndSeed[idx] = next;
		return (next >> 16) & 0x7FFF;
	}

	public static int Rand_GetRange(int iSeed, int iRange) => iRange <= 0 ? 0 : Rand_Get(iSeed) % iRange;
	public static int Rand_GetBetween(int iSeed, int iMin, int iMax) => iMax <= iMin ? iMin : iMin + Rand_GetRange(iSeed, iMax - iMin + 1);
	public static float Rand_GetBetween(int iSeed, float iMin, float iMax) => iMin + (iMax - iMin) * Rand_GetFloatOne(iSeed);
	public static float Rand_GetFloatOne(int iSeed) => (float)Rand_Get(iSeed) / 32767f;

	public unsafe static void Rand_ShuffleRange(int iSeed, int* pInts, int iCount, int iSwaps)
	{
		if (pInts == null || iCount <= 1) return;
		for (int i = 0; i < iSwaps; i++)
		{
			int a = Rand_GetRange(iSeed, iCount);
			int b = Rand_GetRange(iSeed, iCount);
			int tmp = pInts[a];
			pInts[a] = pInts[b];
			pInts[b] = tmp;
		}
	}

	public static float MPHtoFPF(float a) => a * 0.024444444f;
	public static float FPFtoMPH(float a) => a * 40.909088f;
	public static float FPFtoMPS(float a) => a * 18.288f;
	public static float MPStoFPF(float a) => a * 0.054680664f;
}
