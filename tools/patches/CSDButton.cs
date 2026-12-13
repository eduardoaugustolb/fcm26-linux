using UnityEngine;
using UnityEngine.UI;

public class CSDButton : Button
{
	public Canvas parentCanvas;

	protected override void OnCanvasGroupChanged()
	{
		if (parentCanvas == null)
			AttachParentCanvas();
		if (parentCanvas != null && parentCanvas.enabled)
			base.OnCanvasGroupChanged();
	}

	public void AttachParentCanvas()
	{
		parentCanvas = GetComponentInParent<Canvas>();
	}
}
