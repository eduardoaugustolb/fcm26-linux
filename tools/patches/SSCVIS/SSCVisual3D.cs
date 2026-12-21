using System;
using System.Collections;
using System.Collections.Generic;
using NDraw;
using SSCEngine;
using UnityEngine;
using UnityEngine.SceneManagement;

namespace SSCVIS
{
	public class SSCVisual3D
	{
		public class Team
		{
			public Texture2D kitTex;
			public int eKitStyle;
			public Color32[] cCols;
			public Color32[] cColsKeeper;
		}

		private struct TAvatarSettings
		{
			public int body, age, head, skinColIndex, hair, facialHair, hairColourIndex, glasses, clothes, eyes, bottoms;
			public TAvatarSettings(int avatarID)
			{
				body = age = head = skinColIndex = hair = facialHair = hairColourIndex = glasses = clothes = eyes = bottoms = 0;
			}
		}

		public class ManagerParts { public Transform top; public Transform bottom; }

		public enum HLPhase
		{
			Initialised = 0, Highlight = 1, OffsideReplay = 2, GoalCelebration = 3,
			ManagerReaction = 4, HighlightReplay1 = 5, HighlightReplay2 = 6,
			PostGameReplay = 7, Idle = 8, Intro = 9, WalkOff = 10
		}

		private delegate bool HLUpdate(float rate);

		private bool isActive;
		private int devicePerformaceLevel = 2;
		private GameObject hlVisualParent;
		private SSCVisPlayer[] pPlayers;
		private SSCBall pBall;
		public HLCameras hlCameras;
		private GameObject goalAsset, ballAsset, goalLObject, goalRObject;
		public GameObject Manager, ManagerOpp;
		public int iManagerAvatarID, iManagerOppAvatarID;
		public SSCData.ETeam usersTeam;
		public bool bIsNight;
		public Replay3D rep;
		public Animation3D animations;
		public static float feetToMeters = 0.3048f;
		private SSCData.ETeam focusTeam;
		private bool crowdOn = true;
		public static Drawer DebugDrawer;
		public Club managersClub, opponentClub;
		private Team[] tTeams = new Team[2] { new Team(), new Team() };
		public Matrix4x4[] bp;
		private Hashtable HierarchyMapIndex;
		private List<Transform> hlist;
		public static SSCVisual3D currentInstance;
		private float fCameraDepth = 0.5f;
		public bool bSkipPlayback;
		public HLPhase phase = HLPhase.Initialised;
		public bool bShowFlagUp;
		private HLUpdate update;
		private bool _isShootout;
		private int iNext;
		private int lastreplay;
		private SetUp SSCSetup;
		private Match SSCMatch;
		private float highlightTiming;
		private static int iLastManagerTalkAnim;
		private static float fManagerShowTime;
		public Action OnReplayGoal;
		private ECamModes lastUsedCamera;
		public GoalNets goalNets = new GoalNets();
		private static string[] stadiumlevels = new string[]
		{
			"3dassets/stadiums/HLSTD_NonLeague",
			"3dassets/stadiums/HLSTD_League2",
			"3dassets/stadiums/HLSTD_League1",
			"3dassets/stadiums/HLSTD_Championship",
			"3dassets/stadiums/HLSTD_PremierLower",
			"3dassets/stadiums/HLSTD_PremierHigher",
			"3dassets/stadiums/HLSTD_Premium"
		};
		private int stadiumID, stadiumLevel;
		private float crowdDensity = 0.75f;
		private SSCData.EWeather weather;
		private SSCData.EPitch pitchPattern;
		private GameObject stadiumAsset, stadiumObj, adBoardsAsset, adBoardsObj;
		private StadiumHL StadHL;
		private UprMesh pitchObj;
		public static Vector3[] toTunnel = new Vector3[] { new Vector3(-40f, 0f, 0f), new Vector3(-55f, 0f, 0f) };
		private static int[] maxLevelsPerStadiumFoVisual = new int[] { 4, 4, 4, 4, 4, 4, 4 };
		private List<GameObject> shrinkCrowdDisableList = new List<GameObject>();
		private List<GameObject> crowdNodes = new List<GameObject>();
		private Scene stadiumScene;
		private Action _stadiumLoadedCallback;

		private BallPhys _liveBallPhys = new BallPhys();
		private bool _goalTriggered;

		public GameObject PlayerModel { get; private set; }
		public GameObject BlobShadow { get; private set; }
		public static float metersToFeet => 3.28084f;
		public float fZMulti { get; set; } = 1f;
		public bool bShowReplaysAndManagerReaction { get; set; } = true;
		public float CrowdDensity => crowdDensity;

		public SSCVisPlayer GetPlayer(int i) => pPlayers != null && i >= 0 && i < pPlayers.Length ? pPlayers[i] : null;
		public static void DbgDrawLine(Vector3 s, Vector3 e, Color color) { }
		public void SetDevicePerformaceLevel(int level) => devicePerformaceLevel = level;
		public int GetDevicePerformaceLevel() => devicePerformaceLevel;
		public void SetUserTeam(SSCData.ETeam team) => usersTeam = team;

		public void SetManagerAvatar(int avatarID, Club club) { iManagerAvatarID = avatarID; managersClub = club; }
		public void SetManagerOpponentAvatar(int avatarID, Club club) { iManagerOppAvatarID = avatarID; opponentClub = club; }

		public void SetTeam(int i, int style, Color32[] cols, Color32[] colsKeeper)
		{
			if (tTeams == null) tTeams = new Team[2] { new Team(), new Team() };
			if (i < 0 || i >= tTeams.Length) return;
			if (tTeams[i] == null) tTeams[i] = new Team();
			tTeams[i].eKitStyle = style;
			tTeams[i].cCols = cols;
			tTeams[i].cColsKeeper = colsKeeper;
		}

		public void SetHairAndSkinColours(SkinnedMeshRenderer[] meshes, Material hair, Material skin, int hairColID, int skinColID) { }

		public void PlayerSetVisual(SSCData.ETeam iteam, int playerIndex, int iAvatarID, int iShirtnumber, bool keeper)
		{
			int idx = (iteam == SSCData.ETeam.HOME ? 0 : 11) + Mathf.Clamp(playerIndex, 0, 10);
			SSCVisPlayer p = GetPlayer(idx);
			if (p == null) return;
			p.iCurAvatarID = iAvatarID;
			p.iCurShirt = iShirtnumber;
			if (p.playerObj != null && tTeams != null)
			{
				Team t = tTeams[(int)iteam];
				Color32[] src = keeper ? t?.cColsKeeper : t?.cCols;
				if (src != null && src.Length > 0)
				{
					Color col = src[0];
					Renderer[] rends = p.playerObj.GetComponentsInChildren<Renderer>(true);
					MaterialPropertyBlock mpb = new MaterialPropertyBlock();
					mpb.SetColor("_Color", col);
					mpb.SetColor("_Color_R", col);
					for (int r = 0; r < rends.Length; r++)
						if (rends[r] != null) rends[r].SetPropertyBlock(mpb);
				}
			}
		}

		public void Destroy()
		{
			hlCameras?.Destroy();
			if (pPlayers != null)
				for (int i = 0; i < pPlayers.Length; i++) pPlayers[i]?.DestroyObjects();
			if (hlVisualParent != null) UnityEngine.Object.Destroy(hlVisualParent);
			if (currentInstance == this) currentInstance = null;
			isActive = false;
		}

		public static void ShowManagers(bool active)
		{
			if (currentInstance == null) return;
			if (currentInstance.Manager != null) currentInstance.Manager.SetActive(active);
			if (currentInstance.ManagerOpp != null) currentInstance.ManagerOpp.SetActive(active);
		}

		public void HideAllButKeyAndOpposingKeeper() { }
		public static void ShowHighlightPlayers(bool active)
		{
			if (currentInstance?.pPlayers == null) return;
			for (int i = 0; i < currentInstance.pPlayers.Length; i++)
				if (currentInstance.pPlayers[i]?.playerObj != null)
					currentInstance.pPlayers[i].playerObj.SetActive(active);
		}

		public void SetFocusTeamEnd(SSCData.ETeam team, SSCData.EEnd end) { focusTeam = team; fZMulti = end == SSCData.EEnd.NORTH ? 1f : -1f; }
		public void SetCameraParamters(float fDepth) => fCameraDepth = fDepth;
		public bool GetActive() => isActive;

		public void SetActive(bool state)
		{
			isActive = state;
			if (hlVisualParent != null) hlVisualParent.SetActive(state);
			hlCameras?.SetActive(state);
		}

		private void SetClothingColours(SkinnedMeshRenderer[] top, SkinnedMeshRenderer[] bottoms, TAvatarSettings avatar, Color clubPrimary, Color clubSecondary) { }
		public GameObject ManagerInstantiate(int iAvatarValue, Club club, Vector3 pos) => null;

		public void LoadAssets(bool nightMatch, Action stadiumLoadedCallback = null)
		{
			bIsNight = nightMatch;
			PlayerModel = Resources.Load<GameObject>("3dassets/player/prefab_Male");
			BlobShadow = Resources.Load<GameObject>("3dassets/BlobShadow");
			goalAsset = Resources.Load<GameObject>("3dassets/Goals");
			ballAsset = Resources.Load<GameObject>("3dassets/Ball");
			animations = new Animation3D();
			animations.LoadAnimations();
			StadiumLoad(nightMatch, stadiumLoadedCallback);
		}

		public void Initialise()
		{
			currentInstance = this;
			SSCVisPlayer.SetVisual(this);
			if (hlVisualParent == null)
				hlVisualParent = new GameObject("SSCVisual3D_Root");
			if (pPlayers == null)
			{
				pPlayers = new SSCVisPlayer[22];
				for (int i = 0; i < 22; i++)
				{
					int team = i < 11 ? 0 : 1;
					int slot = i % 11;
					float z = (team == 0 ? -1f : 1f) * (slot == 0 ? 52f : (slot < 5 ? 32f : (slot < 9 ? 14f : 4f)));
					float x = slot == 0 ? 0f : ((slot % 4) - 1.5f) * 14f;
					pPlayers[i] = new SSCVisPlayer(team, slot, new Vector3(x, 0f, z), team == 0 ? 0 : 32768);
					pPlayers[i].InitialisePlayerModel(hlVisualParent.transform);
				}
			}
			if (pBall == null)
			{
				pBall = new SSCBall();
				if (ballAsset != null) pBall.go = UnityEngine.Object.Instantiate(ballAsset, Vector3.up * 0.2f, Quaternion.identity, hlVisualParent.transform);
				else
				{
					pBall.go = GameObject.CreatePrimitive(PrimitiveType.Sphere);
					pBall.go.transform.SetParent(hlVisualParent.transform, false);
					pBall.go.transform.localScale = Vector3.one * 0.5f;
					Collider col = pBall.go.GetComponent<Collider>();
					if (col != null) UnityEngine.Object.Destroy(col);
				}
			}
			if (goalAsset != null && goalLObject == null)
			{
				goalLObject = UnityEngine.Object.Instantiate(goalAsset, new Vector3(0f, 0f, -58f), Quaternion.identity, hlVisualParent.transform);
				goalRObject = UnityEngine.Object.Instantiate(goalAsset, new Vector3(0f, 0f, 58f), Quaternion.Euler(0f, 180f, 0f), hlVisualParent.transform);
				StyleGoalNets(goalLObject);
				StyleGoalNets(goalRObject);
				goalNets.SetGoalMesh(goalLObject.GetComponentInChildren<MeshDeform>(true), 0);
				goalNets.SetGoalMesh(goalRObject.GetComponentInChildren<MeshDeform>(true), 1);
			}
			if (pitchObj == null)
			{
				pitchObj = Pitch.Create(SSCData.iSSCVisualLayer, 1f, weather, pitchPattern, Color.red);
				if (pitchObj?.go != null) pitchObj.go.transform.SetParent(hlVisualParent.transform, false);
			}
			if (stadiumObj == null)
				StadiumLoad(bIsNight, _stadiumLoadedCallback);
			GameObject lightPrefab = Resources.Load<GameObject>("3dassets/HighlightsLight");
			if (lightPrefab != null) UnityEngine.Object.Instantiate(lightPrefab, hlVisualParent.transform, false);
			else
			{
				GameObject lightGo = new GameObject("SSC_DirLight");
				lightGo.transform.SetParent(hlVisualParent.transform, false);
				lightGo.transform.rotation = Quaternion.Euler(48f, -32f, 0f);
				Light lt = lightGo.AddComponent<Light>();
				lt.type = LightType.Directional;
				lt.intensity = bIsNight ? 0.85f : 1.15f;
			}
			if (hlCameras == null)
			{
				hlCameras = new HLCameras(this);
				hlCameras.CameraCreate(fCameraDepth, SSCData.iSSCVisualLayer);
				hlCameras.SetTargetObject(pBall.go.transform, true);
			}
			isActive = true;
			StartIntro();
		}

		public SSCVisPlayer GetKeyPlayer() => GetPlayer(focusTeam == SSCData.ETeam.HOME ? 9 : 20);
		public void StartWalkOff() { phase = HLPhase.WalkOff; highlightTiming = 0f; update = WalkOffUpdate; ChooseCameraForPhase(phase); }
		public void SetReturnToKickOff() { phase = HLPhase.Idle; update = IdleUpdate; }
		public bool ShowFlagUp() => bShowFlagUp;
		public bool IsReplayShowing() => phase == HLPhase.HighlightReplay1 || phase == HLPhase.HighlightReplay2 || phase == HLPhase.PostGameReplay;
		public bool ChooseReplay1() => bShowReplaysAndManagerReaction;
		public bool ChooseManagerReaction() => bShowReplaysAndManagerReaction;
		public void PostGameReplay_Start(int index) { lastreplay = index; StartHighlight(HLPhase.PostGameReplay, false); }

		public void StartHighlight(HLPhase phaseSetting, bool isShootout = false)
		{
			phase = phaseSetting;
			_isShootout = isShootout;
			highlightTiming = 0f;
			_goalTriggered = false;
			_liveBallPhys.Reset();
			float dir = fZMulti >= 0f ? 1f : -1f;
			_liveBallPhys.SetPosition(new Vector3(0f, 0.25f, dir * (isShootout ? 46f : 32f)));
			_liveBallPhys.vVelocity = new Vector3(UnityEngine.Random.Range(-0.12f, 0.12f), 0.24f, dir * 1.1f);
			_liveBallPhys.fSpeed = _liveBallPhys.vVelocity.magnitude;
			_liveBallPhys.SetSpinAxis(0.15f, 160f);
			PositionPlayersForHighlight(dir);
			if (pBall?.go != null) pBall.go.transform.position = _liveBallPhys.vPosition;
			if (hlCameras != null && pBall?.go != null) hlCameras.SetTargetObject(pBall.go.transform, true);
			ChooseCameraForPhase(phase);
			update = HighlightUpdate;
		}

		private void StyleGoalNets(GameObject goalRoot)
		{
			if (goalRoot == null) return;
			Shader transparent = Shader.Find("Sprites/Default");
			foreach (Renderer r in goalRoot.GetComponentsInChildren<Renderer>(true))
			{
				if (r != null && r.name.IndexOf("Net", StringComparison.OrdinalIgnoreCase) >= 0 && transparent != null)
				{
					Material m = new Material(transparent);
					m.color = new Color(0.92f, 0.94f, 0.96f, 0.32f);
					r.sharedMaterial = m;
				}
			}
		}

		private void PositionPlayersForHighlight(float dir)
		{
			if (pPlayers == null) return;
			Shader kitShader = Shader.Find("Unlit/Color") ?? Shader.Find("Standard");
			Color homeCol = (tTeams != null && tTeams[0]?.cCols != null && tTeams[0].cCols.Length > 0) ? (Color)tTeams[0].cCols[0] : new Color(0.14f, 0.16f, 0.18f, 1f);
			Color awayCol = (tTeams != null && tTeams[1]?.cCols != null && tTeams[1].cCols.Length > 0) ? (Color)tTeams[1].cCols[0] : new Color(0.94f, 0.96f, 0.98f, 1f);
			for (int i = 0; i < pPlayers.Length; i++)
			{
				SSCVisPlayer p = pPlayers[i];
				if (p?.playerObj == null) continue;
				int slot = i % 11;
				bool isDefending = (dir >= 0f) ? (p.iTeam == 1) : (p.iTeam == 0);
				Vector3 pos = slot == 0
					? new Vector3(0f, 0f, isDefending ? dir * 56.5f : -dir * 52f)
					: (isDefending
						? new Vector3(((slot % 4) - 1.5f) * 8f, 0f, dir * (46f - (slot / 4) * 9f))
						: new Vector3(((slot % 4) - 1.5f) * 9f, 0f, dir * (31f + (slot == 9 ? 0f : -(slot / 4) * 8f))));
				p.vPos = pos;
				p.playerObj.transform.position = pos;
				p.playerObj.transform.rotation = Quaternion.LookRotation(new Vector3(0f, 0f, isDefending ? -dir : dir));
				if (kitShader != null)
				{
					Color jc = slot == 0 ? new Color(0.92f, 0.78f, 0.12f, 1f) : (p.iTeam == 0 ? homeCol : awayCol);
					foreach (Renderer r in p.playerObj.GetComponentsInChildren<Renderer>(true))
					{
						if (r == null || r.sharedMaterial == null) continue;
						string rn = r.sharedMaterial.name + " " + r.name;
						if (rn.IndexOf("Kit", StringComparison.OrdinalIgnoreCase) >= 0 || rn.IndexOf("Clothes", StringComparison.OrdinalIgnoreCase) >= 0)
						{
							Material km = new Material(kitShader);
							km.color = jc;
							r.sharedMaterial = km;
						}
					}
				}
				if (p.unityAnim != null && Animation3D.animDB != null)
				{
					int clipIdx = slot == 0 ? (int)Animation3D.EAnimation3D.GSTAND : (int)Animation3D.EAnimation3D.RUN;
					AnimationClip clip = (clipIdx < Animation3D.animDB.Length && Animation3D.animDB[clipIdx] != null) ? Animation3D.animDB[clipIdx].clip : null;
					if (clip != null) p.StartAnim(p.unityAnim, clip, UnityEngine.Random.Range(0f, clip.length), 0.1f);
				}
			}
		}

		public bool HighlightUpdate(float fRate)
		{
			highlightTiming += Mathf.Min(fRate, 0.25f);
			_liveBallPhys.Update();
			Vector3 pos = _liveBallPhys.vPosition;
			pos.x = Mathf.Clamp(pos.x, -38f, 38f);
			pos.z = Mathf.Clamp(pos.z, -60f, 60f);
			if (pBall?.go != null)
			{
				pBall.go.transform.position = pos;
				pBall.go.transform.rotation = _liveBallPhys.qOrientation;
			}
			if (!_goalTriggered && Mathf.Abs(pos.z) >= 57.5f && Mathf.Abs(pos.x) <= 7.5f)
			{
				_goalTriggered = true;
				goalNets.SetGoal(1f, pos.z >= 0f ? 1 : 0, pos, _liveBallPhys.vVelocity);
				OnReplayGoal?.Invoke();
			}
			goalNets.Pitch_RenderGoals();
			if (pPlayers != null)
			{
				float step = Mathf.Min(fRate, 0.05f) * 2.2f;
				for (int i = 0; i < pPlayers.Length; i++)
				{
					if (pPlayers[i]?.playerObj == null || (i % 11) == 0) continue;
					Vector3 pp = pPlayers[i].playerObj.transform.position + pPlayers[i].playerObj.transform.forward * step;
					pp.x = Mathf.Clamp(pp.x, -36f, 36f);
					pp.z = Mathf.Clamp(pp.z, -55f, 55f);
					pPlayers[i].playerObj.transform.position = pp;
				}
			}
			hlCameras?.UpdateCamera();
			return highlightTiming >= 4.0f;
		}

		public bool WalkOffUpdate(float fRate) { highlightTiming += fRate; hlCameras?.UpdateCamera(); return highlightTiming >= 2.5f; }
		public void StartManagerReaction() { phase = HLPhase.ManagerReaction; highlightTiming = 0f; update = ManagerReactionUpdate; ChooseCameraForPhase(phase); }
		public bool ManagerReactionUpdate(float fRate) { highlightTiming += fRate; hlCameras?.UpdateCamera(); return highlightTiming >= 1.5f; }
		public void SkipReplays() { bSkipPlayback = true; phase = HLPhase.Idle; update = IdleUpdate; }
		public void StartHighlightReplay1() { StartHighlight(HLPhase.HighlightReplay1, _isShootout); }
		public bool HighlightReplay1Update(float fRate) => HighlightUpdate(fRate);
		public bool HighlightShortSimmedUpdate(float fRate) => HighlightUpdate(fRate);
		public void StartIntro() { phase = HLPhase.Intro; highlightTiming = 0f; update = IdleUpdate; ChooseCameraForPhase(phase); }
		public void StartIdle(bool withCrowd = false) { phase = HLPhase.Idle; CrowdShow(withCrowd); update = IdleUpdate; ChooseCameraForPhase(phase); }
		public bool IdleUpdate(float fRate) { hlCameras?.UpdateCamera(); return false; }

		public bool Update(float fRate)
		{
			if (!isActive || update == null) return false;
			return update(fRate);
		}

		public void ChooseCameraForPhase(HLPhase phase)
		{
			if (hlCameras == null) return;
			ECamModes mode = ECamModes.TV_STANDARD;
			switch (phase)
			{
			case HLPhase.Intro: mode = ECamModes.STADIUMINTRO; break;
			case HLPhase.Idle: mode = ECamModes.STADIUMPAN; break;
			case HLPhase.GoalCelebration: mode = ECamModes.CELEBRATION; break;
			case HLPhase.ManagerReaction: mode = ECamModes.MANAGERSIDE; break;
			case HLPhase.HighlightReplay1: mode = ECamModes.BEHINDGOAL; break;
			case HLPhase.HighlightReplay2: mode = ECamModes.ABOVEGOAL; break;
			case HLPhase.Highlight: mode = _isShootout ? ECamModes.PENALTY : ECamModes.SHOOTER_BEHIND; break;
			}
			lastUsedCamera = mode;
			hlCameras.CameraSetType(mode, true);
		}
		public StadiumHL GetStadHL() => StadHL;
		public void SetCrowdAttendanceRatio(float density) => crowdDensity = Mathf.Clamp01(density);
		public void SetWeather(SSCData.EWeather eW) => weather = eW;
		public void SetPitch(SSCData.EPitch eP) => pitchPattern = eP;
		public void SetStadiumLevel(int stad, int level) { stadiumID = stad; stadiumLevel = Mathf.Clamp(level, 0, stadiumlevels.Length - 1); }
		public static void ShowPitch(bool state) { if (currentInstance?.pitchObj?.go != null) currentInstance.pitchObj.go.SetActive(state); }
		public void AddCrowdCharacterToDisableList(GameObject crowdCharacter) { if (crowdCharacter != null) shrinkCrowdDisableList.Add(crowdCharacter); }
		public void CrowdDisableHalfCharacters(bool disabled) { for (int i = 0; i < shrinkCrowdDisableList.Count; i++) if (shrinkCrowdDisableList[i] != null) shrinkCrowdDisableList[i].SetActive(!disabled); }
		public void RegisterCrowdNode(GameObject crowdNode) { if (crowdNode != null && !crowdNodes.Contains(crowdNode)) crowdNodes.Add(crowdNode); }
		public void CrowdShow(bool state) { crowdOn = state; for (int i = 0; i < crowdNodes.Count; i++) if (crowdNodes[i] != null) crowdNodes[i].SetActive(state); }
		public void CreateCrowd() { }
		public void StadiumLoad(bool nightMatch, Action stadiumLoadedCallback = null)
		{
			bIsNight = nightMatch;
			_stadiumLoadedCallback = stadiumLoadedCallback;
			string path = stadiumlevels[Mathf.Clamp(stadiumLevel, 0, stadiumlevels.Length - 1)];
			stadiumAsset = Resources.Load<GameObject>(path);
			if (stadiumAsset != null && hlVisualParent != null && stadiumObj == null) { stadiumObj = UnityEngine.Object.Instantiate(stadiumAsset, hlVisualParent.transform, false); StadHL = stadiumObj.GetComponentInChildren<StadiumHL>(true); }
			_stadiumLoadedCallback?.Invoke();
		}
		public void StadiumLoaded(Scene scene, LoadSceneMode mode) { stadiumScene = scene; _stadiumLoadedCallback?.Invoke(); }
		public void StadiumUnload() { if (stadiumObj != null) { UnityEngine.Object.Destroy(stadiumObj); stadiumObj = null; } }
	}
}
