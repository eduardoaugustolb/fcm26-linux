using System;
using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.Rendering;

[RequireComponent(typeof(CanvasGroup))]
public class UIManager : MonoBehaviour
{
	public static UIManager Instance;

	public Transform _backgroundContainer;

	public Transform _foregroundContainer;

	private CanvasGroup m_canvasGroup;

	public EventSystem m_eventSystem;

	private int m_inputLockCount;

	public bool InputLocked()
	{
		return m_inputLockCount > 0;
	}

	private void Awake()
	{
		Instance = this;
		m_canvasGroup = GetComponent<CanvasGroup>();
	}

	private void OnDestroy()
	{
		if (Instance == this)
			Instance = null;
	}

	public void LockInput()
	{
		m_inputLockCount++;
		// M2.3 probe evidence: the smoke log must show the lock counter
		// returning to 0 after every transition (EventSystem re-enabled).
		Debug.Log("[ui-lock] LockInput count=" + m_inputLockCount);
		if (m_eventSystem.enabled)
			m_eventSystem.enabled = false;
	}

	public void UnlockInput()
	{
		m_inputLockCount--;
		if (m_inputLockCount < 0)
			Debug.LogWarning("[ui-lock] UnlockInput abaixo de zero, clamp para 0");
		if (m_inputLockCount > 0)
		{
			Debug.Log("[ui-lock] UnlockInput count=" + m_inputLockCount);
			return;
		}
		m_inputLockCount = 0;
		Debug.Log("[ui-lock] UnlockInput count=0");
		if (!m_eventSystem.enabled)
			m_eventSystem.enabled = true;
	}

	public void UnlockInput(float delay)
	{
		StartCoroutine(UnlockDelay(delay));
	}

	private IEnumerator UnlockDelay(float delay)
	{
		yield return new WaitForSeconds(delay);
		UnlockInput();
	}

	public void Hide()
	{
		m_canvasGroup.alpha = 0f;
	}

	public void Show()
	{
		m_canvasGroup.alpha = 1f;
	}
}

internal static class SmokeTrace
{
	internal static readonly bool Enabled = Environment.GetEnvironmentVariable("FCM26_SMOKE") == "1";
	private static readonly bool Fast = Enabled && Environment.GetEnvironmentVariable("FCM26_SMOKE_FAST") == "1";
	private static float? originalTimeScale;
	private static int originalRenderInterval;

	[RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
	private static void ObserveScenes()
	{
		if (Enabled)
			UnityEngine.SceneManagement.SceneManager.sceneLoaded += (scene, _) => Log("scene " + scene.name);
	}

	internal static void Log(string message)
	{
		if (Enabled)
			Debug.Log("[smoke] " + message);
	}

	internal static void Fixture(string action, Fixture fixture)
	{
		if (!Enabled || fixture == null)
			return;
		Log($"{action} {(byte)fixture._compID} {fixture._gameID} {(int)fixture.GetMatchDate().ToOADate()} "
			+ $"{fixture._homeTeamID} {fixture._awayTeamID} {(fixture._played ? 1 : 0)} "
			+ $"{fixture._homeScore} {fixture._awayScore} {fixture._homePenalties} {fixture._awayPenalties}");
	}

	internal static void Tick(int tick)
	{
		if (!Enabled)
			return;
		if (tick == 5 || tick == 25 || tick % 100 == 0)
			Log($"tick {tick}");
		if (Fast && tick == 50 && originalTimeScale == null)
		{
			originalTimeScale = Time.timeScale;
			originalRenderInterval = OnDemandRendering.renderFrameInterval;
			Time.timeScale = 6f;
			OnDemandRendering.renderFrameInterval = 8;
			Log("fast-rate 6 render-interval 8");
		}
	}

	internal static void ResetRate()
	{
		if (originalTimeScale is float saved)
		{
			Time.timeScale = saved;
			OnDemandRendering.renderFrameInterval = originalRenderInterval;
			originalTimeScale = null;
		}
	}
}
