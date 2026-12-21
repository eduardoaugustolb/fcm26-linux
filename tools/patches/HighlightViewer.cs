using System;
using System.Collections.Generic;
using SSCVIS;
using UnityEngine;
using UnityEngine.UI;

public class HighlightViewer : MonoBehaviour
{
	private static HighlightViewer _Instance;

	public GameObject hlOverlaysCanvas;
	public Camera MainUICamera;
	public GameObject BackgroundImageParent;
	public SSCVisual3D tSSCVisual;
	private MatchEngine _matchEngine;
	private Action callback;
	public GameObject _replayIcon;
	public GameObject _skipTouchArea;
	public GameObject _offsideFlag;
	public GameObject _goaScoredObj;
	public GameObject _teamScoredObj;
	public GameObject _scoreBanner;
	public Avatar _goalScorer;
	public Text _goalScorerName;
	public Text _goalText;
	public GameObject _penaltyObj;
	public Avatar _penaltyWinner;
	public CompetitionBadge competitionBadge;
	public ClubBadge homeTeamBadge;
	public Text homeTeamName;
	public Text homeTeamScore;
	public ClubBadge awayTeamBadge;
	public Text awayTeamName;
	public Text awayTeamScore;
	public Text matchTime;
	public GameObject penaltyMissObj;
	private Player keyPlayer;
	private SSCData.ETeam keyTeam;
	private CamView currentView;
	private bool scoreBarInitialised;
	private int highlightTimeMinutes;
	private float highlightTimeSeconds;
	private bool penaltyShootout;
	public List<int> sentOffIDs = new List<int>();
	public bool isReplayMode;
	private int curreplay;
	private int homeScore;
	private int awayScore;
	public Action replaysComplete;
	private CanvasGroup _hiddenActiveMatchGroup;
	private List<Canvas> _hiddenCanvases = new List<Canvas>();

	public static HighlightViewer Instance => _Instance;

	public void SetMatchEngine(MatchEngine matchEngine) => _matchEngine = matchEngine;

	public void OnDestroy()
	{
		if (tSSCVisual != null)
		{
			tSSCVisual.Destroy();
			tSSCVisual = null;
		}
		if (_Instance == this)
			_Instance = null;
	}

	public void InitialiseVisual()
	{
		_Instance = this;
		if (tSSCVisual == null)
		{
			tSSCVisual = new SSCVisual3D();
			tSSCVisual.SetDevicePerformaceLevel(2);
			tSSCVisual.LoadAssets(false);
			tSSCVisual.Initialise();
			tSSCVisual.SetActive(false);
			if (SmokeTrace.Enabled)
				SmokeTrace.Log("hl3d init ok");
		}
		if (!scoreBarInitialised && GameController.Instance != null)
			ScoreBarInit(GameController.Instance.GetTodaysFixture());
		if (_matchEngine != null)
			SetScoreBar(_matchEngine.GetHomeScore(), _matchEngine.GetAwayScore(), _matchEngine.GetMatchTime());
		SetIntro();
	}

	public void SetIntro()
	{
		tSSCVisual?.StartIntro();
	}

	public void SetIdle()
	{
		tSSCVisual?.StartIdle(true);
		tSSCVisual?.SetActive(false);
		if (_hiddenActiveMatchGroup != null)
		{
			_hiddenActiveMatchGroup.alpha = 1f;
			_hiddenActiveMatchGroup.interactable = true;
			_hiddenActiveMatchGroup.blocksRaycasts = true;
			_hiddenActiveMatchGroup = null;
		}
		if (_hiddenCanvases != null)
		{
			for (int i = 0; i < _hiddenCanvases.Count; i++)
				if (_hiddenCanvases[i] != null) _hiddenCanvases[i].enabled = true;
			_hiddenCanvases.Clear();
		}
		if (MainUICamera != null)
			MainUICamera.enabled = true;
		if (BackgroundImageParent != null)
			BackgroundImageParent.SetActive(true);
		if (hlOverlaysCanvas != null)
			hlOverlaysCanvas.SetActive(false);
	}

	public void UpdateTeamKits(bool homeTeam, MatchKit kit)
	{
		if (tSSCVisual == null || kit == null)
			return;
		Color32 primary = kit.color1;
		Color32 secondary = kit.color2;
		Color32 shorts = kit.color3;
		tSSCVisual.SetTeam(homeTeam ? 0 : 1, (int)kit.kitStyle, new Color32[] { primary, secondary, shorts }, new Color32[] { Color.green, Color.white, Color.black });
	}

	public void SetScoreBar(int home, int away, int time)
	{
		homeScore = home;
		awayScore = away;
		int mins = time > 150 ? time / 60 : time;
		highlightTimeMinutes = mins;
		if (homeTeamScore != null) homeTeamScore.text = home.ToString();
		if (awayTeamScore != null) awayTeamScore.text = away.ToString();
		if (matchTime != null) matchTime.text = mins + "'";
	}

	private void ScoreBarInit(Fixture match)
	{
		if (match == null) return;
		if (homeTeamName != null && match._homeTeam != null) homeTeamName.text = match._homeTeam._clubName;
		if (awayTeamName != null && match._awayTeam != null) awayTeamName.text = match._awayTeam._clubName;
		if (homeTeamBadge != null && match._homeTeam != null) homeTeamBadge.SetBadge(match._homeTeam);
		if (awayTeamBadge != null && match._awayTeam != null) awayTeamBadge.SetBadge(match._awayTeam);
		scoreBarInitialised = true;
	}

	private void UpdateScoreBar(int team, bool preGoal)
	{
		if (_matchEngine != null)
			SetScoreBar(_matchEngine.GetHomeScore(), _matchEngine.GetAwayScore(), _matchEngine.GetMatchTime());
	}

	public void PenaltyShootoutStarted() => penaltyShootout = true;

	public void AddSentOff(int index)
	{
		if (sentOffIDs == null) sentOffIDs = new List<int>();
		if (!sentOffIDs.Contains(index)) sentOffIDs.Add(index);
	}

	public void UpdatePlayerVisuals(SSCData.ETeam team, Player[] players)
	{
		if (tSSCVisual == null || players == null) return;
		for (int i = 0; i < players.Length && i < 11; i++)
		{
			if (players[i] != null)
				tSSCVisual.PlayerSetVisual(team, i, 0, players[i]._shirtNumber, i == 0);
		}
	}

	public void SetPlayersWalkToTunnel() => tSSCVisual?.StartWalkOff();

	public bool ShowSaveParryHighlight(Action completionCallback, int matchState)
	{
		callback = completionCallback;
		if (tSSCVisual == null) InitialiseVisual();
		tSSCVisual?.StartHighlight(SSCVisual3D.HLPhase.Highlight, false);
		StartHighlight();
		return true;
	}

	public bool ShowShotHighlight(Action completionCallback, SSCData.ETeam attackingTeam, MatchEvent eventType, int matchState, ShotType shotType = ShotType.ShortShot, Player keyPlayer1 = null, Player keyPlayer2 = null, bool shootout = false, bool resultedInCorner = false)
	{
		callback = completionCallback;
		keyTeam = attackingTeam;
		keyPlayer = keyPlayer1;
		penaltyShootout = shootout;
		if (tSSCVisual == null) InitialiseVisual();
		tSSCVisual?.SetFocusTeamEnd(attackingTeam, attackingTeam == SSCData.ETeam.HOME ? SSCData.EEnd.NORTH : SSCData.EEnd.SOUTH);
		tSSCVisual?.StartHighlight(SSCVisual3D.HLPhase.Highlight, shootout);
		StartHighlight();
		if (eventType == MatchEvent.Goal && keyPlayer1 != null)
			ShowGoalScorerPanel(keyPlayer1);
		return true;
	}

	public bool ShowFoulHighlight(Action completionCallback, SSCData.ETeam attackingTeam, MatchEvent eventType, int matchState, Player fouler = null, Player foulee = null)
	{
		callback = completionCallback;
		keyTeam = attackingTeam;
		keyPlayer = foulee ?? fouler;
		if (tSSCVisual == null) InitialiseVisual();
		tSSCVisual?.StartHighlight(SSCVisual3D.HLPhase.Highlight, false);
		StartHighlight();
		return true;
	}

	private void StartHighlight()
	{
		tSSCVisual?.SetActive(true);
		if (_hiddenCanvases == null) _hiddenCanvases = new List<Canvas>();
		if (_hiddenCanvases.Count == 0)
		{
			Canvas overlayRoot2 = hlOverlaysCanvas != null ? hlOverlaysCanvas.GetComponent<Canvas>() : null;
			foreach (Canvas c in UnityEngine.Object.FindObjectsOfType<Canvas>())
			{
				if (c != null && c.enabled && c != overlayRoot2 && (hlOverlaysCanvas == null || !hlOverlaysCanvas.transform.IsChildOf(c.transform)))
				{
					c.enabled = false;
					_hiddenCanvases.Add(c);
				}
			}
		}
		Canvas overlayRoot = hlOverlaysCanvas != null ? hlOverlaysCanvas.GetComponent<Canvas>() : null;
		if (MainUICamera != null && hlOverlaysCanvas != null)
		{
			if (overlayRoot != null && overlayRoot.renderMode == RenderMode.ScreenSpaceOverlay)
				MainUICamera.enabled = false;
		}
		if (BackgroundImageParent != null) BackgroundImageParent.SetActive(false);
		if (hlOverlaysCanvas != null) hlOverlaysCanvas.SetActive(true);
		if (_skipTouchArea != null) _skipTouchArea.SetActive(true);
		if (_replayIcon != null) _replayIcon.SetActive(isReplayMode);
		if (!scoreBarInitialised && GameController.Instance != null)
			ScoreBarInit(GameController.Instance.GetTodaysFixture());
		UpdateScoreBar(-1, true);
		if (SmokeTrace.Enabled)
			SmokeTrace.Log($"hl3d start mode={(isReplayMode ? "replay" : "live")} team={keyTeam} shootout={penaltyShootout} hid={_hiddenCanvases.Count}");
	}

	public bool IsUICameraEnabled() => MainUICamera == null || MainUICamera.enabled;

	public void SetReplayMode(bool state)
	{
		isReplayMode = state;
		if (_replayIcon != null) _replayIcon.SetActive(state);
	}

	private void Update()
	{
		if (tSSCVisual == null || !tSSCVisual.GetActive())
			return;
		if (isReplayMode)
			UpdateReplays();
		else
			UpdateHighlight();
	}

	public void ShowReplay()
	{
		isReplayMode = true;
		curreplay = 0;
		tSSCVisual?.PostGameReplay_Start(0);
		StartHighlight();
	}

	private void UpdateReplays()
	{
		if (tSSCVisual != null && tSSCVisual.Update(Time.deltaTime))
		{
			isReplayMode = false;
			SetIdle();
			replaysComplete?.Invoke();
		}
	}

	private void PostGoalComms() { }

	private void UpdateHighlight()
	{
		if (tSSCVisual != null && tSSCVisual.Update(Time.deltaTime))
		{
			if (SmokeTrace.Enabled)
				SmokeTrace.Log("hl3d end");
			HideGoalScorerPanel();
			SetIdle();
			Action cb = callback;
			callback = null;
			cb?.Invoke();
		}
	}

	public void ShowPenaltyMissedPanel(Player penaltyTaker)
	{
		if (penaltyMissObj != null) penaltyMissObj.SetActive(true);
	}

	public void ShowGoalScorerPanel(Player scorer)
	{
		if (_goaScoredObj != null) _goaScoredObj.SetActive(true);
		if (_goalScorerName != null && scorer != null) _goalScorerName.text = scorer._playerName;
	}

	public void HideGoalScorerPanel()
	{
		if (_goaScoredObj != null) _goaScoredObj.SetActive(false);
		if (_penaltyObj != null) _penaltyObj.SetActive(false);
		if (penaltyMissObj != null) penaltyMissObj.SetActive(false);
	}

	public void ShowPenaltyPanel(Player penaltyWinner)
	{
		if (_penaltyObj != null) _penaltyObj.SetActive(true);
	}

	public void SkipReplay()
	{
		tSSCVisual?.SkipReplays();
		HideGoalScorerPanel();
		SetIdle();
		if (isReplayMode)
		{
			isReplayMode = false;
			replaysComplete?.Invoke();
		}
		else
		{
			Action cb = callback;
			callback = null;
			cb?.Invoke();
		}
	}
}
