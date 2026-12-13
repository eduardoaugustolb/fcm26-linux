using System;
using UnityEngine;
using UnityEngine.UI;

public class ProcessingPanel : BasePanel
{
	public Text _currentStage;

	public void OnEnable()
	{
		GameController.ProcessingStageChanged += StageUpdated;
	}

	public void OnDisable()
	{
		GameController.ProcessingStageChanged -= StageUpdated;
	}

	public override void BringIn(bool calledByManager)
	{
		base.BringIn(calledByManager);
		if (calledByManager)
			StageUpdated(0);
	}

	public void StageUpdated(int stage)
	{
		if (_currentStage == null)
			return;
		string tip = null;
		switch (stage)
		{
			case 0:
				tip = I2.Loc.ScriptLocalization.PotentialIncome;
				break;
			case 1:
				tip = I2.Loc.ScriptLocalization.Change_Philosophy;
				break;
			case 2:
				tip = I2.Loc.ScriptLocalization.Reserves;
				break;
			case 3:
				tip = I2.Loc.ScriptLocalization.UnitedArabEmirates;
				break;
			case 4:
				tip = I2.Loc.ScriptLocalization.IncreaseCapcity;
				break;
			case 5:
				// Binary entry 5 virtual-dispatches on this panel; leave text.
				return;
			default:
				tip = I2.Loc.ScriptLocalization.PlayersWantStyleChangeManager;
				break;
		}
		if (!string.IsNullOrEmpty(tip))
			_currentStage.text = tip;
	}
}
