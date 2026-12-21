using UnityEngine;

namespace SSCVIS
{
	public class HLCameras
	{
		public delegate void UpdateCameraDelegate(HLCameras cam);

		private Camera cam;
		private SSCVisual3D visual3D;
		private Vector3 tvCamPos = new Vector3(72f, 26f, 0f);
		private bool bSkipTending;
		public ECamModes iCamMode;
		public Transform camTargetObject;
		private Vector3 vCamTargF;
		private Vector3 vCamPosition;
		public Vector3 vCamTargOffset = new Vector3(0f, 1.2f, 0f);
		public float fFoV = 35f;
		public UpdateCameraDelegate camUpdate;
		public UpdateCameraDelegate[] cameraUpdates;

		public void SetTVPosition(Vector3 pos) => tvCamPos = pos;

		public HLCameras(SSCVisual3D visual3D)
		{
			this.visual3D = visual3D;
			cameraUpdates = new UpdateCameraDelegate[(int)ECamModes.COUNT];
			cameraUpdates[(int)ECamModes.TV_STANDARD] = CamTVStandard;
			cameraUpdates[(int)ECamModes.TV_ALT] = CamTVAlt1;
			cameraUpdates[(int)ECamModes.TV_ALT2] = CamTVAlt2;
			cameraUpdates[(int)ECamModes.TOPDOWN] = CamTopDown;
			cameraUpdates[(int)ECamModes.TOPDOWN_LP] = CamTopDown_LP;
			cameraUpdates[(int)ECamModes.SIDE_LP] = CamTV_LP;
			cameraUpdates[(int)ECamModes.ABOVEGOAL] = CamTVAboveGoal;
			cameraUpdates[(int)ECamModes.ABOVEGOAL_LP] = CamTVAboveGoal_LP;
			cameraUpdates[(int)ECamModes.BEHINDGOAL] = CamTVBehindGoal;
			cameraUpdates[(int)ECamModes.SHOOTER_BEHIND] = CamBehindShooter;
			cameraUpdates[(int)ECamModes.SHOOTER_AHEAD] = CamAheadOfShooter;
			cameraUpdates[(int)ECamModes.PENALTY] = CamPenalty;
			cameraUpdates[(int)ECamModes.FREEKICK] = CamFreeKick;
			cameraUpdates[(int)ECamModes.MANAGERSIDE] = CamManager;
			cameraUpdates[(int)ECamModes.MANAGERFRONT] = CamManagerFront;
			cameraUpdates[(int)ECamModes.STADIUMPAN] = CamStadiumPan;
			cameraUpdates[(int)ECamModes.STADIUMINTRO] = CamStadiumIntro;
			cameraUpdates[(int)ECamModes.CELEBRATION] = CamCelebration;
			camUpdate = CamTVStandard;
		}

		public void Destroy()
		{
			if (cam != null)
			{
				Object.Destroy(cam.gameObject);
				cam = null;
			}
		}

		public void SetActive(bool active)
		{
			if (cam != null)
				cam.gameObject.SetActive(active);
		}

		public void SetTargetObject(Transform targetObj, bool setInstant = false)
		{
			camTargetObject = targetObj;
			bSkipTending = setInstant;
			if (targetObj != null && setInstant)
				vCamTargF = targetObj.position + vCamTargOffset;
		}

		public void CameraCreate(float fDepth, int iLayer)
		{
			if (cam != null)
			{
				cam.depth = fDepth;
				return;
			}
			GameObject go = new GameObject("SSC_HighlightCamera");
			go.layer = iLayer;
			cam = go.AddComponent<Camera>();
			cam.depth = fDepth;
			cam.fieldOfView = fFoV;
			cam.nearClipPlane = 0.3f;
			cam.farClipPlane = 800f;
			cam.clearFlags = CameraClearFlags.SolidColor;
			cam.backgroundColor = new Color(0.18f, 0.28f, 0.42f, 1f);
			cam.transform.position = tvCamPos;
			cam.transform.LookAt(Vector3.zero);
		}

		public void CameraSetType(ECamModes mode, bool bFastCut = true)
		{
			iCamMode = mode;
			bSkipTending = bFastCut;
			int idx = (int)mode;
			if (cameraUpdates != null && idx >= 0 && idx < cameraUpdates.Length && cameraUpdates[idx] != null)
				camUpdate = cameraUpdates[idx];
		}

		public void UpdateCamera()
		{
			if (cam == null)
				return;
			camUpdate?.Invoke(this);
			bSkipTending = false;
		}

		private void ApplyPose(Vector3 targetPos, Vector3 lookTarget, float fov)
		{
			if (cam == null)
				return;
			float t = bSkipTending ? 1f : Mathf.Clamp01(Time.deltaTime * 5f);
			vCamPosition = Vector3.Lerp(vCamPosition, targetPos, t);
			vCamTargF = Vector3.Lerp(vCamTargF, lookTarget, t);
			cam.transform.position = vCamPosition;
			cam.transform.LookAt(vCamTargF);
			cam.fieldOfView = Mathf.Lerp(cam.fieldOfView, fov, t);
		}

		private Vector3 TargetPos() => camTargetObject != null ? camTargetObject.position + vCamTargOffset : Vector3.zero;

		public static void CamTVStandard(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(new Vector3(c.tvCamPos.x, c.tvCamPos.y, t.z * 0.65f), t, 35f);
		}

		public static void CamTVAlt1(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(new Vector3(55f, 18f, t.z * 0.7f + 12f), t, 38f);
		}

		public static void CamTVAlt2(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(new Vector3(-55f, 18f, t.z * 0.7f), t, 38f);
		}

		public static void CamTV_LP(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(new Vector3(68f, 22f, t.z * 0.5f), t, 34f);
		}

		public static void CamTopDown(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(new Vector3(0f, 82f, t.z - 8f), t, 45f);
		}

		public static void CamTopDown_LP(HLCameras c) => CamTopDown(c);

		public static void CamTVAboveGoal(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			float side = t.z >= 0f ? 1f : -1f;
			c.ApplyPose(new Vector3(12f, 20f, side * 78f), t, 42f);
		}

		public static void CamTVAboveGoal_LP(HLCameras c) => CamTVAboveGoal(c);

		public static void CamTVBehindGoal(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			float side = t.z >= 0f ? 1f : -1f;
			c.ApplyPose(new Vector3(0f, 9f, side * 80f), t, 44f);
		}

		public static void CamBehindShooter(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			float dir = t.z >= 0f ? -1f : 1f;
			c.ApplyPose(t + new Vector3(-4f, 4.5f, dir * 16f), t + new Vector3(0f, 1f, -dir * 12f), 42f);
		}

		public static void CamAheadOfShooter(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			float dir = t.z >= 0f ? 1f : -1f;
			c.ApplyPose(t + new Vector3(6f, 4f, dir * 16f), t, 38f);
		}

		public static void CamPenalty(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			float side = t.z >= 0f ? 1f : -1f;
			c.ApplyPose(new Vector3(3f, 4.2f, side * 34f), new Vector3(0f, 1.5f, side * 58f), 40f);
		}

		public static void CamFreeKick(HLCameras c) => CamBehindShooter(c);

		public static void CamManager(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(t + new Vector3(6f, 2.2f, 5f), t + Vector3.up * 1.4f, 34f);
		}

		public static void CamManagerFront(HLCameras c)
		{
			Vector3 t = c.TargetPos();
			c.ApplyPose(t + new Vector3(4f, 2.0f, -5f), t + Vector3.up * 1.4f, 34f);
		}

		public static void CamCelebration(HLCameras vis)
		{
			Vector3 t = vis.TargetPos();
			float a = Time.time * 0.45f;
			vis.ApplyPose(t + new Vector3(Mathf.Cos(a) * 14f, 4.5f, Mathf.Sin(a) * 14f), t, 36f);
		}

		public static void CamStadiumPan(HLCameras c)
		{
			float a = Time.time * 0.16f;
			c.ApplyPose(new Vector3(Mathf.Cos(a) * 90f, 36f, Mathf.Sin(a) * 90f), Vector3.zero, 44f);
		}

		public static void CamStadiumIntro(HLCameras c)
		{
			float a = Time.time * 0.25f;
			c.ApplyPose(new Vector3(Mathf.Sin(a) * 75f, 28f, Mathf.Cos(a) * 75f), Vector3.zero, 46f);
		}
	}
}
