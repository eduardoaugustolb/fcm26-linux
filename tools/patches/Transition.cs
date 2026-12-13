using System;
using UnityEngine;

[Serializable]
public class Transition
{
	public enum TransitionType
	{
		Translate = 0,
		Scale = 1,
		Fade = 2
	}

	public Tweener.Type m_easing;

	public TransitionType m_type;

	public Vector2 m_startVec2;

	public Vector2 m_endVec2;

	public float m_startValue;

	public float m_endValue;

	public Color m_startColor;

	public Color m_endColor;

	public float m_time;

	public float m_delay;

	private Vector3 currentVec3;

	public bool UpdateTransition(RectTransform transform, CanvasGroup canvasGroup, float time)
	{
		float t = time - m_delay;
		if (t < 0f)
			return false;
		switch (m_type)
		{
			case TransitionType.Translate:
				if (t >= m_time)
				{
					if (transform != null)
						transform.anchoredPosition = m_endVec2;
					return true;
				}
				if (transform != null)
				{
					float fraction = Tweener.Tween(m_easing, t, 0f, 1f, m_time, 0f, 0f);
					transform.anchoredPosition = new Vector2(
						m_startVec2.x + (m_endVec2.x - m_startVec2.x) * fraction,
						m_startVec2.y + (m_endVec2.y - m_startVec2.y) * fraction);
				}
				return false;
			case TransitionType.Scale:
				if (t > m_time)
				{
					if (transform != null)
						transform.localScale = new Vector3(m_endVec2.x, m_endVec2.y, 0f);
					return true;
				}
				if (transform != null)
				{
					float fraction = Tweener.Tween(m_easing, t, 0f, 1f, m_time, 0f, 0f);
					transform.localScale = new Vector3(
						m_startVec2.x + (m_endVec2.x - m_startVec2.x) * fraction,
						m_startVec2.y + (m_endVec2.y - m_startVec2.y) * fraction,
						0f);
				}
				return false;
			case TransitionType.Fade:
				if (t > m_time)
				{
					if (canvasGroup != null)
						canvasGroup.alpha = m_endValue;
					return true;
				}
				if (canvasGroup != null)
				{
					float fraction = Tweener.Tween(m_easing, t, 0f, 1f, m_time, 0f, 0f);
					canvasGroup.alpha = m_startValue + (m_endValue - m_startValue) * fraction;
				}
				return false;
			default:
				return true;
		}
	}
}
