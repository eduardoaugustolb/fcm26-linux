using System;
using UnityEngine;
using UnityEngine.UI;

[RequireComponent(typeof(TransitionManager))]
[RequireComponent(typeof(Canvas))]
[RequireComponent(typeof(CanvasGroup))]
public class BasePanel : MonoBehaviour
{
	protected static int PanelsQueued;

	protected int m_queueID;

	protected PanelGroup m_parentGroup;

	protected int m_panelIndex;

	public bool m_startActive;

	public bool m_hideInactive;

	public bool m_allowBackOnEsc;

	protected bool m_bActive;

	public Action BringInStarted;

	public Action BringInComplete;

	public Action DismissStarted;

	public Action DismissComplete;

	public Image primaryColTitleBarImage;

	public Text[] secondaryColText;

	[HideInInspector]
	public Canvas m_canvas;

	[HideInInspector]
	public CanvasGroup m_canvasGroup;

	[HideInInspector]
	public Animator m_panelAnimator;

	protected TransitionManager m_transitionManager;

	public virtual void Awake()
	{
		m_transitionManager = GetComponent<TransitionManager>();
		m_canvas = GetComponent<Canvas>();
		m_canvasGroup = GetComponent<CanvasGroup>();
		m_panelAnimator = GetComponent<Animator>();
		ColourTitleBar();
	}

	public virtual PanelGroup GetParentGroup()
	{
		return m_parentGroup;
	}

	public virtual int GetGroupIndex()
	{
		return m_panelIndex;
	}

	public virtual void SetParentGroup(PanelGroup parent, int index)
	{
		m_parentGroup = parent;
		m_panelIndex = index;
		if (m_startActive)
		{
			if (parent.m_activePanelIndex < 0)
			{
				parent.m_activePanelIndex = index;
				m_bActive = true;
				if (m_hideInactive)
				{
					EnsureComponents();
					m_canvas.enabled = true;
				}
				if (SmokeTrace.Enabled)
					SmokeTrace.Log("panel initial " + GetType().Name);
			}
			else
			{
				Debugger.Print("SetParentGroup : " + parent.m_groupID);
			}
		}
		else if (m_hideInactive)
		{
			EnsureComponents();
			m_canvas.enabled = false;
			m_canvasGroup.ignoreParentGroups = true;
			m_canvasGroup.interactable = false;
		}
	}

	public void BringIn()
	{
		ColourTitleBar();
		if (m_parentGroup != null)
		{
			m_parentGroup.ShowPanel(this, true);
			Debugger.Print("BringIn : " + gameObject.name);
		}
		else
		{
			throw new Exception("Panel has no parent group on " + gameObject.name);
		}
	}

	public virtual void BringIn(bool calledByManager)
	{
		if (calledByManager)
		{
			if (IsTransitioning())
				m_transitionManager.GetCanvasGroup();
			if (m_hideInactive)
				m_canvas.enabled = true;
			m_bActive = true;
			m_canvasGroup.ignoreParentGroups = false;
			m_canvasGroup.interactable = true;
			UIManager.Instance.LockInput();
			if (BringInStarted != null)
				BringInStarted();
			m_transitionManager.PlayTransition(TransitionPlacement.BringIn, SmokeTrace.Enabled
				? (Action)(() =>
				{
					BringInCompleteEvent();
					SmokeTrace.Log("panel open " + GetType().Name);
				})
				: BringInCompleteEvent);
		}
		else
		{
			m_parentGroup.ShowPanel(this, true);
		}
	}

	public virtual void BringInCompleteEvent()
	{
		UIManager.Instance.UnlockInput();
		if (BringInComplete != null)
			BringInComplete();
	}

	public void PlayPanelAnimator()
	{
		if (m_panelAnimator == null)
			m_panelAnimator = GetComponent<Animator>();
		// Binary resets and sets a cached StringToHash trigger here; the trigger
		// name was not recovered (no StartUp panel carries an Animator).
	}

	private void Update()
	{
		if (GetParentGroup().IsGroupActive() && m_bActive)
		{
			if (m_allowBackOnEsc && m_parentGroup != null && !IsTransitioning() && Input.GetKeyDown(KeyCode.Escape))
				GoToLastPanel();
			else
				ActivePanelUpdate();
		}
	}

	public virtual void ActivePanelUpdate()
	{
	}

	public virtual void Dismiss(bool calledByManager)
	{
		if (calledByManager)
		{
			if (IsTransitioning())
				m_transitionManager.GetCanvasGroup();
			UIManager.Instance.LockInput();
			if (DismissStarted != null)
				DismissStarted();
			m_transitionManager.PlayTransition(TransitionPlacement.Dismiss, DismissCompleteEvent);
		}
		else
		{
			m_parentGroup.HidePanel(this, true);
		}
	}

	public virtual void DismissCompleteEvent()
	{
		UIManager.Instance.UnlockInput();
		if (DismissComplete != null)
			DismissComplete();
		m_canvasGroup.ignoreParentGroups = true;
		m_canvasGroup.interactable = false;
		m_bActive = false;
		if (m_hideInactive)
			m_canvas.enabled = false;
		if (SmokeTrace.Enabled)
			SmokeTrace.Log("panel closed " + GetType().Name);
	}

	public virtual void Dismiss()
	{
		Debugger.Print("Dismiss : " + gameObject.name);
		Dismiss(false);
	}

	public void Toggle()
	{
		if (m_parentGroup != null)
			m_parentGroup.TogglePanel(this);
		else
			Debugger.Print("Toggle : " + gameObject.name);
	}

	public bool IsTransitioning()
	{
		if (this == null || gameObject == null)
			return false;
		if (m_transitionManager == null)
			m_transitionManager = GetComponent<TransitionManager>();
		if (m_transitionManager == null)
			return false;
		return m_transitionManager.IsTransitioning();
	}

	public bool IsActive()
	{
		return m_bActive && m_parentGroup.IsGroupActive();
	}

	public void GoToLastPanel()
	{
		if (m_parentGroup != null)
			m_parentGroup.PreviousPanel();
	}

	public void ColourTitleBar()
	{
		// Binary tints primaryColTitleBarImage from a theme palette via
		// Utils.GetRandomElements; palette source not recovered (cosmetic only).
	}

	private void EnsureComponents()
	{
		if (m_canvas == null)
			m_canvas = GetComponent<Canvas>();
		if (m_canvasGroup == null)
			m_canvasGroup = GetComponent<CanvasGroup>();
	}
}
