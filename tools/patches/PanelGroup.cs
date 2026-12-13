using System;
using System.Collections.Generic;
using UnityEngine;

[Serializable]
public class PanelGroup
{
	public string m_groupID;

	public BasePanel[] m_panels;

	public bool isPopupGroup;

	[HideInInspector]
	public int m_activePanelIndex;

	public PanelBackground m_background;

	public bool m_playTransitionSound;

	public GoGames_Enums.SFX m_inSound;

	public GoGames_Enums.SFX m_outSound;

	private List<BasePanel> m_panelHistory;

	public BasePanel m_parentPanel;

	public PanelGroup()
	{
		m_panelHistory = new List<BasePanel>();
	}

	public bool IsGroupActive()
	{
		return m_parentPanel == null || m_parentPanel.IsActive();
	}

	public bool IsPanelActive()
	{
		return m_activePanelIndex >= 0;
	}

	public void PreviousPanel()
	{
		if (m_panelHistory == null)
			m_panelHistory = new List<BasePanel>();
		if (m_panelHistory.Count >= 1)
		{
			BasePanel previous = m_panelHistory[m_panelHistory.Count - 1];
			ShowPanel(previous, false);
			m_panelHistory.RemoveAt(m_panelHistory.Count - 1);
		}
	}

	public void NextPanel()
	{
		int next = m_activePanelIndex + 1;
		if (next >= m_panels.Length)
			next = 0;
		ShowPanel(m_panels[next], true);
	}

	public void TogglePanel(BasePanel panel)
	{
		if (panel == null)
			return;
		if (panel.GetParentGroup() != this)
			return;
		Debugger.Print("TogglePanel : " + panel.gameObject.name);
		if (panel.GetGroupIndex() == m_activePanelIndex)
			HidePanel(panel, true);
		else
			ShowPanel(panel, true);
	}

	public void ShowPanel(BasePanel panel, bool storePrevious)
	{
		if (panel == null)
			Debugger.Print("ShowPanel : " + m_activePanelIndex);
		if (m_activePanelIndex >= 0 && panel.GetGroupIndex() != m_activePanelIndex)
			HidePanel(m_panels[m_activePanelIndex], storePrevious);
		else if (m_activePanelIndex >= 0)
			return;
		if (m_playTransitionSound && SoundManager.Get() != null && !SoundManager.Get().IsSoundEffectPlaying(m_inSound))
			SoundManager.Get().PlaySoundEffect(m_inSound, false);
		panel.BringIn(true);
		if (m_background != null)
			m_background.Show();
		m_activePanelIndex = panel.GetGroupIndex();
	}

	public void HidePanel(BasePanel panel, bool storePrevious)
	{
		if (panel.GetGroupIndex() == m_activePanelIndex)
		{
			if (m_playTransitionSound && SoundManager.Get() != null && !SoundManager.Get().IsSoundEffectPlaying(m_outSound))
				SoundManager.Get().PlaySoundEffect(m_outSound, false);
			panel.Dismiss(true);
			if (storePrevious)
				AddToPreviousPanels(panel);
			if (m_background != null)
				m_background.Hide();
			m_activePanelIndex = -1;
		}
	}

	public void AddToPreviousPanels(BasePanel panel)
	{
		if (m_panelHistory == null)
			m_panelHistory = new List<BasePanel>();
		m_panelHistory.Add(panel);
	}
}
