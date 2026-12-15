using System;
using System.Collections.Generic;
using UnityEngine;

[RequireComponent(typeof(CanvasGroup))]
public class TransitionManager : MonoBehaviour
{
	[Serializable]
	public class TransitionCollection
	{
		public List<Transition> transitions;
	}

	public bool m_unscaledTime;

	private bool m_bIsTransitioning;

	private List<Transition> m_activeTransitions;

	[HideInInspector]
	public TransitionCollection[] m_transitions;

	private float m_activeTime;

	private RectTransform m_transform;

	private CanvasGroup m_canvasGroup;

	private Action TransitionCompleteEvent;

	public bool IsTransitioning()
	{
		return m_bIsTransitioning;
	}

	private void Awake()
	{
		m_transform = GetComponent<RectTransform>();
		m_canvasGroup = GetComponent<CanvasGroup>();
	}

	public CanvasGroup GetCanvasGroup()
	{
		return m_canvasGroup;
	}

	public void ForceEndTransitions()
	{
		if (m_activeTransitions == null)
			return;
		for (int i = 0; i < m_activeTransitions.Count;)
		{
			Transition transition = m_activeTransitions[i];
			if (transition.UpdateTransition(m_transform, m_canvasGroup, transition.m_time + transition.m_delay + 1f))
			{
				m_activeTransitions.RemoveAt(i);
				continue;
			}
			i++;
		}
		if (m_activeTransitions.Count == 0 && TransitionCompleteEvent != null)
		{
			TransitionCompleteEvent();
			TransitionCompleteEvent = null;
		}
	}

	public void PlayTransition(TransitionPlacement placement, Action TransitionComplete)
	{
		// M2.3 desktop guard: keyboard input (ESC) is polled in Update and
		// can re-enter while a transition is still running, unlike mouse
		// input which the EventSystem lock blocks. Superseding the pending
		// transition without firing its callback would lose the matching
		// UnlockInput and leave the counter stuck above 0. Compensate the
		// lost unlock here; the superseded panel-state callback is dropped
		// because the new transition's completion sets the final state.
		if (TransitionCompleteEvent != null)
		{
			TransitionCompleteEvent = null;
			m_activeTransitions = new List<Transition>();
			Debug.Log("[ui-lock] transition superseded, lock compensated");
			if (UIManager.Instance != null)
				UIManager.Instance.UnlockInput();
		}
		TransitionCollection collection = m_transitions[(int)placement];
		if (collection.transitions.Count >= 1)
		{
			m_activeTransitions = new List<Transition>(collection.transitions);
			TransitionCompleteEvent = TransitionComplete;
			m_activeTime = 0f;
			m_bIsTransitioning = true;
			return;
		}
		if (TransitionComplete != null)
			TransitionComplete();
		Debug.Log("No Transition exists on panel: " + gameObject.name);
	}

	private void Update()
	{
		if (!m_bIsTransitioning)
			return;
		m_activeTime += m_unscaledTime ? Time.unscaledDeltaTime : Time.deltaTime;
		for (int i = 0; i < m_activeTransitions.Count;)
		{
			Transition transition = m_activeTransitions[i];
			if (transition.UpdateTransition(m_transform, m_canvasGroup, m_activeTime))
			{
				m_activeTransitions.RemoveAt(i);
				continue;
			}
			i++;
		}
		if (m_activeTransitions.Count == 0)
		{
			m_bIsTransitioning = false;
			if (TransitionCompleteEvent != null)
			{
				TransitionCompleteEvent();
				TransitionCompleteEvent = null;
			}
		}
	}
}
