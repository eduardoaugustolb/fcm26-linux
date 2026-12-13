using System;
using PlayFab;
using PlayFab.ClientModels;
using UnityEngine;
using UnityEngine.UI;

public class LoginPanel : BasePanel
{
	public const string lastlogInCustomID = "LastlogInCustomID";

	public const float errorMsgTime = 3f;

	public CreateAccountPanel createAccountPanel;

	public LoadSaveGamePanel loadSaveGamePanel;

	public Text errorMsg;

	public GameObject errorContaier;

	public GameObject isVIP;

	public GameObject notVIP;

	public GameObject logInEmailButton;

	private float errorMsgRemainTime;

	private bool loginStarted;

	private static string loginErrorString;

	private bool waitingForVipCheck;

	public override void BringIn(bool calledByManager)
	{
		base.BringIn(calledByManager);
		if (!calledByManager)
			return;
		// Binary (0x139fd7c) tails into a CloudDataManager.Instance method.
		CloudDataManager clouds = CloudDataManager.Instance;
		if (clouds != null)
			clouds.LoginStarted();
	}

	public override void BringInCompleteEvent()
	{
		base.BringInCompleteEvent();
		if (isVIP != null)
			isVIP.SetActive(false);
		if (notVIP != null)
			notVIP.SetActive(true);
		if (loginErrorString != null && loginErrorString.Length > 0)
		{
			ShowErrorMsg(loginErrorString);
		}
		else
		{
			HideErrorMsg();
		}
	}

	public void DoPlayfabLogin(Action<LoginResult> resultCallback, Action<PlayFabError> errorCallback)
	{
		LoginWithCustomIDRequest request = new LoginWithCustomIDRequest
		{
			CustomId = SystemInfo.deviceUniqueIdentifier,
			CreateAccount = true,
			TitleId = PlayFabSettings.TitleId
		};
		PlayFabClientAPI.LoginWithCustomID(request, resultCallback, errorCallback);
	}

	private void DoLogin()
	{
		loginStarted = true;
		CloudDataManager clouds = CloudDataManager.Instance;
		if (clouds == null || !clouds.ReadyForLogin() || !clouds.GetInternetAvailable())
		{
			PostLogin();
			return;
		}
		waitingForVipCheck = true;
		GetPlayerCombinedInfoRequestParams infoParams = new GetPlayerCombinedInfoRequestParams
		{
			GetPlayerProfile = true,
			GetTitleData = true
		};
		GetPlayerCombinedInfoRequest request = new GetPlayerCombinedInfoRequest
		{
			InfoRequestParameters = infoParams
		};
		PlayFabClientAPI.GetPlayerCombinedInfo(request,
			delegate (GetPlayerCombinedInfoResult result) { PostLogin(); },
			delegate (PlayFabError error) { OnLoginFailure(error); });
	}

	private void HideErrorMsg()
	{
		if (errorContaier != null)
			errorContaier.SetActive(false);
		if (errorMsg != null)
			errorMsg.gameObject.SetActive(false);
		errorMsgRemainTime = 0f;
	}

	private void ShowErrorMsg(string errorStr)
	{
		if (errorStr == loginErrorString)
			return;
		if (errorMsg != null)
			errorMsg.text = errorStr;
		if (errorContaier != null)
			errorContaier.SetActive(true);
		if (errorMsg != null)
			errorMsg.gameObject.SetActive(true);
		errorMsgRemainTime = errorMsgTime;
	}

	public override void ActivePanelUpdate()
	{
		if (!IsTransitioning() && Input.GetKeyDown(KeyCode.Escape))
			PostLogin();
		if (errorMsgRemainTime > 0f)
		{
			errorMsgRemainTime -= Time.deltaTime;
			if (errorMsgRemainTime <= 0f)
				HideErrorMsg();
		}
		if (!loginStarted)
		{
			CloudDataManager clouds = CloudDataManager.Instance;
			if (clouds != null)
				clouds.LoginStarted();
			DoLogin();
		}
		if (!waitingForVipCheck && logInEmailButton != null)
		{
			CloudDataManager clouds = CloudDataManager.Instance;
			if (clouds != null && clouds.GetInternetAvailable())
				logInEmailButton.SetActive(clouds.GetInternetAvailable());
		}
	}

	public void SkipLogin()
	{
		PostLogin();
	}

	public void NewAccountPressed()
	{
		Dismiss();
		if (createAccountPanel != null)
			createAccountPanel.BringIn();
	}

	public void OnVIPPassPurchased()
	{
	}

	private void PostLogin()
	{
		string deviceString = SystemInfo.deviceUniqueIdentifier;
		// Binary (0x13a0a84) compares a device/platform string against a
		// literal; on match it tail-calls a virtual on this panel (Dismiss),
		// otherwise it brings in the load-save panel when available.
		if (deviceString != null && deviceString.Contains("editor"))
		{
			Dismiss();
			return;
		}
		if (loadSaveGamePanel != null)
			loadSaveGamePanel.BringIn();
	}

	private void OnDeviceLoginSuccess(LoginResult loginResult)
	{
		PostLogin();
	}

	private void OnLoginFailure(PlayFabError error)
	{
		if (error != null)
		{
			loginErrorString = error.GenerateErrorReport();
			Debug.Log(loginErrorString);
			ShowErrorMsg(loginErrorString);
		}
	}
}
