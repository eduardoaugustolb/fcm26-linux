using UnityEngine;
using UnityEngine.UI;

public class FontUtility : MonoBehaviour
{
	public Font standardFont;

	public Font chineseFont;

	public Font KoreanFont;

	private Text textfield;

	private void OnEnable()
	{
		SetupFont();
	}

	private void GetTextField()
	{
		if (textfield == null)
			textfield = GetComponent<Text>();
	}

	public void SetupFont()
	{
		GetTextField();
		if (textfield == null)
			return;
		string language = I2.Loc.LocalizationManager.CurrentLanguage;
		Font wanted;
		if (string.Equals(language, "Chinese"))
			wanted = chineseFont;
		else if (string.Equals(language, "Korean"))
			wanted = KoreanFont;
		else
			wanted = standardFont;
		if (wanted != null && textfield.font != wanted)
			textfield.font = wanted;
	}

	public void RemoveUtil()
	{
		Destroy(this);
	}
}
