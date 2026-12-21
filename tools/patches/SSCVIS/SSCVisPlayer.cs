using UnityEngine;

namespace SSCVIS
{
	public class SSCVisPlayer
	{
		private static SSCVisual3D pSSCVisual;
		public static Vector3[] initialPositions = new Vector3[22];

		public int iTeam;
		public int iIDX;
		public int iCurAvatarID;
		public int iCurShirt;
		public bool hidden;
		public Vector3 vPos;
		public GameObject playerObj;
		public GameObject rigRoot;
		public Animation unityAnim;
		public Transform rightHand;
		public GameObject shadBlobM;
		public GameObject shadBlobL;
		public GameObject shadBlobR;
		public AnimationState primary;
		public AnimationState blend;
		public float blendCur;
		public AnimationClip curPrim;

		public static void SetVisual(SSCVisual3D pv) => pSSCVisual = pv;

		public void ClearAnim()
		{
			primary = null;
			blend = null;
			blendCur = 0f;
			curPrim = null;
		}

		public void StartAnim(Animation anim, AnimationClip newClip, float fTime, float fBlend)
		{
			if (anim == null || newClip == null)
				return;
			if (anim.GetClip(newClip.name) == null)
				anim.AddClip(newClip, newClip.name);
			AnimationState state = anim[newClip.name];
			if (state == null)
				return;
			state.wrapMode = WrapMode.Loop;
			state.time = Mathf.Clamp(fTime, 0f, newClip.length);
			if (fBlend > 0f)
				anim.CrossFade(newClip.name, fBlend);
			else
				anim.Play(newClip.name);
			blend = primary;
			primary = state;
			curPrim = newClip;
			blendCur = fBlend;
		}

		public void Set(Animation anim, float fTime, float fBlend)
		{
			if (anim == null || primary == null)
				return;
			primary.time = Mathf.Clamp(fTime, 0f, primary.length);
			anim.Sample();
		}

		public SSCVisPlayer(int team, int i, Vector3 vStartPos, int curHeading)
		{
			iTeam = team;
			iIDX = i;
			vPos = vStartPos;
			if (i >= 0 && i < initialPositions.Length)
				initialPositions[i] = vStartPos;
		}

		public void DestroyObjects()
		{
			if (playerObj != null)
			{
				Object.Destroy(playerObj);
				playerObj = null;
			}
			rigRoot = null;
			unityAnim = null;
			rightHand = null;
			shadBlobM = null;
			shadBlobL = null;
			shadBlobR = null;
		}

		public void InitialisePlayerModel(Transform visualParent)
		{
			if (playerObj != null)
				return;
			GameObject src = pSSCVisual != null ? pSSCVisual.PlayerModel : null;
			if (src == null)
				src = Resources.Load<GameObject>("3dassets/player/prefab_Male");
			if (src != null)
			{
				playerObj = Object.Instantiate(src, vPos, Quaternion.identity, visualParent);
				playerObj.name = $"SSCPlayer_T{iTeam}_{iIDX}";
			}
			else
			{
				playerObj = GameObject.CreatePrimitive(PrimitiveType.Capsule);
				playerObj.name = $"SSCPlayer_T{iTeam}_{iIDX}";
				if (visualParent != null)
					playerObj.transform.SetParent(visualParent, false);
				playerObj.transform.position = vPos + Vector3.up * 0.9f;
				playerObj.transform.localScale = new Vector3(0.75f, 0.9f, 0.75f);
				Collider col = playerObj.GetComponent<Collider>();
				if (col != null)
					Object.Destroy(col);
			}
			rigRoot = playerObj;
			unityAnim = playerObj.GetComponentInChildren<Animation>(true);
			if (unityAnim == null)
				unityAnim = playerObj.AddComponent<Animation>();
			rightHand = RES3D._FindNodeContains(playerObj.transform, "Hand_R") ?? playerObj.transform;
			if (SSCData.bPlayerBlobShadows && pSSCVisual != null && pSSCVisual.BlobShadow != null)
			{
				shadBlobM = Object.Instantiate(pSSCVisual.BlobShadow, playerObj.transform, false);
				shadBlobM.transform.localPosition = new Vector3(0f, 0.05f, 0f);
				Shader sp = Shader.Find("Sprites/Default");
				Texture2D shTex = Resources.Load<Texture2D>("3dassets/TEXSHADOW");
				if (sp != null)
				{
					Material bm = new Material(sp);
					if (shTex != null) bm.SetTexture("_MainTex", shTex);
					bm.color = new Color(0f, 0f, 0f, 0.35f);
					foreach (Renderer r in shadBlobM.GetComponentsInChildren<Renderer>(true))
						if (r != null) r.sharedMaterial = bm;
				}
			}
		}
	}
}
