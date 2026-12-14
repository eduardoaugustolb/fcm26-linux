import { afterAll, expect, test } from "bun:test";
import { chmod, cp, mkdir, mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

const root = await mkdtemp(join(tmpdir(), "fcm26-rebuild-test-"));
afterAll(() => rm(root, { recursive: true }));

const tools = join(root, "tools");
await mkdir(tools);
for (const file of ["rebuild.ts", "Fcm26LocalBuild.cs", "fix_scene_ref_cycles.py", "rebind_ugui_scripts.py", "apply_body_patches.py", "copy_datasets.py", "copy_datasets.py"]) {
  await cp(join(import.meta.dir, file), join(tools, file));
}
await cp(join(import.meta.dir, "patches"), join(tools, "patches"), { recursive: true });

// Synthetic scene-reference cycle (mirrors tools/test_fix_scene_ref_cycles.py):
// an extracted asset points into the scene object 1002 owned by GameObject 1000.
const SCENE_GUID = "11111111111111111111111111111111";
const ASSET_GUID = "22222222222222222222222222222222";
const SCENE_YAML = `%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!1 &1000
GameObject:
  m_ObjectHideFlags: 0
  m_Component:
  - component: {fileID: 1001}
  - component: {fileID: 1002}
  m_Name: Label
--- !u!114 &1001
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
  m_LocalizeTarget: {fileID: 11400000, guid: ${ASSET_GUID}, type: 2}
--- !u!114 &1002
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
--- !u!114 &1003
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: -765806418, guid: d3e719b59ab71ba3f6b398058c866280, type: 3}
  m_Name:
`;
const ASSET_YAML = `%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!114 &11400000
MonoBehaviour:
  m_ObjectHideFlags: 0
  m_CorrespondingSourceObject: {fileID: 0}
  m_PrefabInstance: {fileID: 0}
  m_PrefabAsset: {fileID: 0}
  m_GameObject: {fileID: 0}
  m_Enabled: 1
  m_EditorHideFlags: 0
  m_Script: {fileID: 11500000, guid: 33333333333333333333333333333333, type: 3}
  m_Name:
  m_EditorClassIdentifier:
  mTarget: {fileID: 1002, guid: ${SCENE_GUID}, type: 2}
`;
await Bun.write(join(root, "cycle-fixture.json"), JSON.stringify({
  sceneYaml: SCENE_YAML, assetYaml: ASSET_YAML, sceneGuid: SCENE_GUID, assetGuid: ASSET_GUID,
}));

const ripper = join(root, "fake-ripper");
await Bun.write(ripper, `#!/usr/bin/env bun
import { mkdir } from "node:fs/promises";
let loaded = false;
const server = Bun.serve({
  hostname: "127.0.0.1",
  port: 0,
  async fetch(request) {
    const path = (await request.formData()).get("Path");
    switch (new URL(request.url).pathname) {
      case "/LoadFile":
        loaded = /\\.(apk|xapk)$/.test(path) && await Bun.file(path).exists();
        return new Response(null, { status: loaded ? 302 : 400 });
      case "/Export/UnityProject":
        if (!loaded) return new Response(null, { status: 400 });
        await mkdir(path + "/ExportedProject/ProjectSettings", { recursive: true });
        await Bun.write(path + "/ExportedProject/ProjectSettings/ProjectVersion.txt", "m_EditorVersion: 6000.0.63f1\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/__JobReflectionRegistrationOutput__1.cs", "[Unity.Jobs.DOTSCompilerGenerated]\\nclass Registration {}\\n");
        const fx = await Bun.file(import.meta.dir + "/cycle-fixture.json").json();
        await Bun.write(path + "/ExportedProject/Assets/Scenes/Main.unity", fx.sceneYaml);
        await Bun.write(path + "/ExportedProject/Assets/Scenes/Main.unity.meta", "guid: " + fx.sceneGuid + "\\n");
        await Bun.write(path + "/ExportedProject/Assets/MonoBehaviour/MonoBehaviour_1.asset", fx.assetYaml);
        await Bun.write(path + "/ExportedProject/Assets/MonoBehaviour/MonoBehaviour_1.asset.meta", "guid: " + fx.assetGuid + "\\n");
        await Bun.write(path + "/ExportedProject/Packages/manifest.json", "{\\"dependencies\\":{}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Plugins/UnityEngine.UI.dll", "synthetic plugin");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Tweener.cs", "// STUB_TWEENER\\npublic static class Tweener {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Transition.cs", "// STUB_TRANSITION\\npublic class Transition {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/TransitionManager.cs", "// STUB_TM\\npublic class TransitionManager {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/BasePanel.cs", "// STUB_BP\\npublic class BasePanel {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PanelGroup.cs", "// STUB_PG\\npublic class PanelGroup {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/UIManager.cs", "// STUB_UI\\npublic class UIManager {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PanelManager.cs", "public class PanelManager : MonoBehaviour\\n{\\n\\tprivate void Awake()\\n\\t{\\n\\t}\\n\\n\\tpublic void GoToLoginPanel()\\n\\t{\\n\\t}\\n\\n\\tpublic void GoToHomeScreenPanel()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LoginPanel.cs", "// STUB_LOGINPANEL\\npublic class LoginPanel {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/ProcessingPanel.cs", "// STUB_PROCESSINGPANEL\\npublic class ProcessingPanel {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CSDButton.cs", "// STUB_CSDBUTTON\\npublic class CSDButton {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FontUtility.cs", "// STUB_FONTUTILITY\\npublic class FontUtility {}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/DataManager.cs", "public class DataManager : MonoBehaviour\\n{\\n\\tprivate static DataManager _instance;\\n\\tpublic CSDUser CurrentUser;\\n\\tpublic static DataManager Instance\\n\\t{\\n\\t\\tget\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tprivate set\\n\\t\\t{\\n\\t\\t}\\n\\t}\\n\\tprivate void Awake()\\n\\t{\\n\\t}\\n\\tprivate void Start()\\n\\t{\\n\\t}\\n\\tprivate System.Collections.IEnumerator Login()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tprivate System.Collections.IEnumerator LoadData1(bool loadLocal, int saveVersion, int saveSlot)\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tprivate void CopyFilesToPersistentDataPath(int dataSet)\\n\\t{\\n\\t}\\n\\tpublic void PostLogin(bool loadLocal, int saveVersion, int saveSlot, int dataSet)\\n\\t{\\n\\t}\\n\\tprivate bool AllDataInitialised()\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\tpublic int GetSaveVersion(int saveSlot)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic void DoesLocalBinarySaveExist(int slot, Callback<int> SaveExists, Callback<int> SaveNotFound)\\n\\t{\\n\\t}\\n\\tpublic void DoesLocalSaveExist(int saveSlot, Callback<int, System.DateTime> SaveExists, Callback<int> SaveNotFound)\\n\\t{\\n\\t}\\n\\tpublic void SaveGame()\\n\\t{\\n\\t}\\n\\tpublic void UpdateGlobalFilePath(int slot, int lastSave)\\n\\t{\\n\\t}\\n\\tpublic void SaveClassObjectList(object classList, string fileName, Action<bool> callback)\\n\\t{\\n\\t}\\n\\tpublic void SaveUserBinary(Action<bool> callback)\\n\\t{\\n\\t}\\n\\tpublic void SavePlayerListBinary(Action<bool> callback)\\n\\t{\\n\\t}\\n\\tpublic void SaveStaffListBinary(Action<bool> callback)\\n\\t{\\n\\t}\\n\\tpublic void SaveClubListBinary(Action<bool> callback)\\n\\t{\\n\\t}\\n\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FixtureManager.cs", "public static class FixtureManager\\n{\\n\\tpublic static void LoadFixtures(string path)\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CSDUser.cs", "public class CSDUser\\n{\\n\\tpublic int _club;\\n\\tpublic string GetFormalName()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic void Deserialize(byte[] data, int saveVersion)\\n\\t{\\n\\t}\\n\\tpublic class TopScorerInfo\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n\\tpublic class MonthlyLeagueAwards\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n\\tpublic class LoanedPlayerMatchStats\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n\\tpublic class LoanedPlayerData\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n\\tpublic class LoanOffer\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n\\tpublic class ClubRecord\\n\\t{\\n\\t\\tpublic byte[] Serialize()\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t\\t{\\n\\t\\t\\treturn 0;\\n\\t\\t}\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CloudDataManager.cs", "public class CloudDataManager : MonoBehaviour\\n{\\n\\tprivate static CloudDataManager _instance;\\n\\tpublic static CloudDataManager Instance\\n\\t{\\n\\t\\tget\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t\\tprivate set\\n\\t\\t{\\n\\t\\t}\\n\\t}\\n\\tprivate void Awake()\\n\\t{\\n\\t}\\n\\tpublic bool ReadyForLogin()\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\tpublic void LoginStarted()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LoadSaveGamePanel.cs", "public class LoadSaveGamePanel : BasePanel\\n{\\n\\tprivate void OnEnable()\\n\\t{\\n\\t}\\n\\tprivate void OnDisable()\\n\\t{\\n\\t}\\n\\tpublic override void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic void OnCloudSaveExists(string[] saveInfo)\\n\\t{\\n\\t}\\n\\tpublic void OnCloudSaveDoesntExist()\\n\\t{\\n\\t}\\n\\tpublic void OnLocalSaveExists(int slot, System.DateTime creationDate)\\n\\t{\\n\\t}\\n\\tpublic void OnLocalSaveDoesntExist(int slot)\\n\\t{\\n\\t}\\n\\tpublic void OnLocalBinarySaveExists(int slot)\\n\\t{\\n\\t}\\n\\tpublic void OnLocalBinarySaveDoesntExist(int slot)\\n\\t{\\n\\t}\\n\\tpublic override void ActivePanelUpdate()\\n\\t{\\n\\t}\\n\\tpublic void ShowSaveGameSlate(int saveSlot)\\n\\t{\\n\\t}\\n\\tpublic void UploadFailed()\\n\\t{\\n\\t}\\n\\tpublic void UploadAbortFinished()\\n\\t{\\n\\t}\\n\\tprivate void EnableButtons(bool enable)\\n\\t{\\n\\t}\\n\\tpublic void OnLoadLocalSave(int useSaveSlot)\\n\\t{\\n\\t}\\n\\tpublic void OnStartNewGame(int useSaveSlot)\\n\\t{\\n\\t}\\n\\tpublic void OnStartNewGameWithoutWarning(int useSaveSlot)\\n\\t{\\n\\t}\\n\\tprivate void ShowLoading()\\n\\t{\\n\\t}\\n\\tprivate void ShowSaving()\\n\\t{\\n\\t}\\n\\tprivate void ShowStartNewGame()\\n\\t{\\n\\t}\\n\\tprivate void ShowError(string errorMsg)\\n\\t{\\n\\t}\\n\\tprivate void OnLoadFailed()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/SettingsPanel.cs", "public class SettingsPanel : BasePanel\\n{\\n\\tpublic override void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic override void Dismiss(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic void InitialiseSettings()\\n\\t{\\n\\t}\\n\\tprivate void ShowUserInfo()\\n\\t{\\n\\t}\\n\\tpublic void OnFaceBook()\\n\\t{\\n\\t}\\n\\tpublic void OnTwitter()\\n\\t{\\n\\t}\\n\\tpublic void OnForum()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LoginPanelEmail.cs", "public class LoginPanelEmail : BasePanel\\n{\\n\\tpublic override void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic void BackPressed()\\n\\t{\\n\\t}\\n\\tprivate void ShowErrorMsg(string newErrorMsg)\\n\\t{\\n\\t}\\n\\tpublic void LoginPressed()\\n\\t{\\n\\t}\\n\\tpublic void OnResetPassword()\\n\\t{\\n\\t}\\n\\tpublic void SkipLogin()\\n\\t{\\n\\t}\\n\\tprivate void PostLogin()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CreateAccountPanel.cs", "public class CreateAccountPanel : BasePanel\\n{\\n\\tpublic override void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tprivate bool HasValidEmailAndPasswordBeenEntered()\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\tpublic void CreateAccountPressed()\\n\\t{\\n\\t}\\n\\tpublic void BackPressed()\\n\\t{\\n\\t}\\n\\tprivate void SetErrorMsg(string errorMsgStr)\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/SelectDataSetPanel.cs", "public class SelectDataSetPanel : BasePanel\\n{\\n\\tprivate int saveSlot;\\n\\tpublic void SetSaveSlot(int selectedSaveSlot)\\n\\t{\\n\\t}\\n\\tpublic void OnStartNewGame(int dataSet)\\n\\t{\\n\\t}\\n\\tpublic override void ActivePanelUpdate()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/HomeScreen_Panel.cs", "public class HomeScreen_Panel : BasePanel\\n{\\n\\tpublic override void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic override void Awake()\\n\\t{\\n\\t}\\n\\tpublic void AdvancePressed()\\n\\t{\\n\\t}\\n\\tpublic void OnSaveGame()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Player.cs", "public class Player\\n{\\n\\tprivate System.DateTime _dob;\\n\\tpublic System.DateTime GetDateOfBirth()\\n\\t{\\n\\t\\treturn default;\\n\\t}\\n\\tpublic int GetAge()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic int GetDobIndex()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\n\\tpublic int GetBestPosition()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic float GetRatingForLocationFromStats(object loc, float def, float mid, float atk, float fin, float crs, float pace)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\n\\tpublic float GetRatingForPositionFromStats(object pos, float def, float mid, float atk, float fin, float crs, float pace)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic float GetPotential()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic int GetBestPositionFromStats(float def, float mid, float atk, float finish, float pace, float crossing, int side)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic int GetRoundedOverallRating()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic bool IsStarPlayer()\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\tpublic int GetGenericMarketValuation()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic int GetGenericPlayerValuation()\\n\\t{\\n\\t\\treturn 0;\\n\\t}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PlayerSeasonStats.cs", "public class PlayerSeasonStats\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PlayerSeasonStatsHistorical.cs", "public class PlayerSeasonStatsHistorical\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PlayerCareerStats.cs", "public class PlayerCareerStats\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Club.cs", "public class Club\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\n\\tpublic int GetClubRating()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic void UpdateClubRating()\\n\\t{\\n\\t}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/ClubHistoryStats.cs", "public class ClubHistoryStats\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Staff.cs", "public class Staff\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/StaffCareerStats.cs", "public class StaffCareerStats\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FinanceController.cs", "public class FinanceController\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\n\\tpublic int GetAverageWage()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic int GetAverageWageForValuations()\\n\\t{\\n\\t\\treturn 0;\\n\\t}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FacilitiesSnapshot.cs", "public class FacilitiesSnapshot : MonoBehaviour\\n{\\n\\tprivate void OnEnable()\\n\\t{\\n\\t}\\n\\tprivate void OnDisable()\\n\\t{\\n\\t}\\n\\tpublic void RefeshPanel()\\n\\t{\\n\\t}\\n\\tpublic void Update()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FinancialSnapshotPanel.cs", "public class FinancialSnapshotPanel : MonoBehaviour\\n{\\n\\tpublic void RefreshPanel()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LeagueSnapshotPanel.cs", "public class LeagueSnapshotPanel : MonoBehaviour\\n{\\n\\tpublic void RefreshPanel(int country, int tier)\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FansSnapshotPanel.cs", "public class FansSnapshotPanel : MonoBehaviour\\n{\\n\\tpublic void RefreshPanel()\\n\\t{\\n\\t}\\n\\tprivate int GetFansConfidenceInYou()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tprivate int GetFansConfidenceInManager()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/JobsScreen_Panel.cs", "public class JobsScreen_Panel : MonoBehaviour\\n{\\n\\tpublic void SelectClub(int club)\\n\\t{\\n\\t}\\n\\tpublic void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tprivate void PopulateJobsList()\\n\\t{\\n\\t}\\n\\tprivate void CreateJobEntries(System.Collections.Generic.List<Club> teams, bool sortFirst, bool doListInReverse, int maxJobOffers)\\n\\t{\\n\\t}\\n\\tprivate void ClearPreviousJobs()\\n\\t{\\n\\t}\\n\\tpublic void BringInCompleteEvent()\\n\\t{\\n\\t}\\n\\n\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/JobButton.cs", "public class JobButton : MonoBehaviour\\n{\\n\\tpublic Toggle GetToggle()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic void UpdateButton()\\n\\t{\\n\\t}\\n\\tpublic void SetTeam(Club newTeam)\\n\\t{\\n\\t}\\n\\tpublic void SetTeam(int newTeamID)\\n\\t{\\n\\t}\\n\\tpublic Club GetTeam()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic void SetParentPanel(JobsPanel parentPanel)\\n\\t{\\n\\t}\\n\\tpublic void OnToggle()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/UserMoraleData.cs", "public class UserMoraleData\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/ConstructionJob.cs", "public class ConstructionJob\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic void Expedite()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PreContractAgreement.cs", "public class PreContractAgreement\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PreContractManager.cs", "public class PreContractManager\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LoanAgreement.cs", "public class LoanAgreement\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/LoanAgreementManager.cs", "public class LoanAgreementManager\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/TargetsController.cs", "public class TargetsController\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FanbaseCampaignController.cs", "public class FanbaseCampaignController\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CompetitionHistoryManager.cs", "public class CompetitionHistoryManager\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tprivate void InitialiseLeagueWinners(int manageableLeagues)\\n\\t{\\n\\t}\\n\\tprivate void InitialiseCupWinners(int manageableCups)\\n\\t{\\n\\t}\\n\\tpublic void SetupHistoryForNewGame()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/UserMessageData.cs", "public class UserMessageData\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/DiaryEntry.cs", "public class DiaryEntry\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CurrentTarget.cs", "public class CurrentTarget\\n{\\n\\tpublic virtual byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic virtual int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PrimaryTarget.cs", "public class PrimaryTarget\\n{\\n\\tpublic override byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic override int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/WeeklyTarget.cs", "public class WeeklyTarget\\n{\\n\\tpublic override byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic override int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/TargetRecord.cs", "public class TargetRecord\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/WeeklyTargetsController.cs", "public class WeeklyTargetsController\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/NewspaperData.cs", "public class NewspaperData\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/SponorshipOffer.cs", "public class SponorshipOffer\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CSDAchievement.cs", "public class CSDAchievement\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CustomFormation.cs", "public class CustomFormation\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CustomFormationManager.cs", "public class CustomFormationManager\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/StartScreenPanel.cs", "public class StartScreenPanel\\n{\\n\\tprivate void Start()\\n\\t{\\n\\t}\\n\\tpublic void StartNewGame()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/AvatarCreationPanel_3D.cs", "public class AvatarCreationPanel_3D\\n{\\n\\tpublic void StartNewGame()\\n\\t{\\n\\t}\\n\\tpublic void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\n\\tprivate void Update()\\n\\t{\\n\\t}\\n\\tprivate bool CanProceeed()\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/UserCreation.cs", "public class UserCreation\\n{\\n\\tpublic void CreateUser(string firstName, string lastName, Country prefCountry, string nationality)\\n\\t{\\n\\t}\\n\\tprivate void Awake()\\n\\t{\\n\\t}\\n\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/DiaryManager.cs", "public class DiaryManager\\n{\\n\\tpublic byte[] Serialize()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic int Deserialize(byte[] data, int index, int saveVersion)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/RoleSelectionPanel.cs", "public class RoleSelectionPanel : MonoBehaviour\\n{\\n\\tpublic void OnSelectDirectorChairman()\\n\\t{\\n\\t}\\n\\tpublic void OnSelectManager()\\n\\t{\\n\\t}\\n\\tpublic void OnSelectManagerChooseAnyClub()\\n\\t{\\n\\t}\\n\\tpublic void OnSelectManagerCareer()\\n\\t{\\n\\t}\\n\\tpublic void OnSelectDirectorChooseAnyClub()\\n\\t{\\n\\t}\\n\\tpublic void OnSelectDirectorCareer()\\n\\t{\\n\\t}\\n\\tpublic void OnFTM()\\n\\t{\\n\\t}\\n\\tpublic void OnFCM()\\n\\t{\\n\\t}\\n\\tpublic void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic void OnBadgeChanged()\\n\\t{\\n\\t}\\n\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/CareerOptionsPanel.cs", "public class CareerOptionsPanel\\n{\\n\\tpublic void BringIn(bool calledByManager)\\n\\t{\\n\\t}\\n\\tpublic void OnBadgeChanged()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Utils.cs", "public static class Utils\\n{\\n\\tpublic static string ToLongDateString(System.DateTime date)\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\n\\tpublic static float RoundToShortFigure(float amount)\\n\\t{\\n\\t\\treturn 0;\\n\\t}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/DateManager.cs", "public class DateManager\\n{\\n\\tprivate static System.DateTime gameDate;\\n\\tpublic static void HardReset()\\n\\t{\\n\\t}\\n\\tpublic static System.DateTime GetDate()\\n\\t{\\n\\t\\treturn default;\\n\\t}\\n\\tpublic static void AdvanceDate()\\n\\t{\\n\\t}\\n\\tpublic static int GetDayIndex()\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n\\tpublic static void SetDate(string date)\\n\\t{\\n\\t}\\n\\tpublic static void SetDate(DateTime newDate)\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/GameController.cs", "public class GameController : MonoBehaviour\\n{\\n\\tpublic static GameController Instance;\\n\\tprivate bool _haltAdvancement;\\n\\tpublic static void Create()\\n\\t{\\n\\t}\\n\\tpublic void Advance()\\n\\t{\\n\\t}\\n\\tinternal void Initialise()\\n\\t{\\n\\t}\\n\\tpublic void SetClub(object club, int term, bool customClub, bool anyClubMode, int userRole)\\n\\t{\\n\\t}\\n\\tpublic Club GetMyClub()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tprivate System.Collections.IEnumerator AdvanceDate()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tprivate void StartAdvance()\\n\\t{\\n\\t}\\n\\tprivate void StopAdvance()\\n\\t{\\n\\t}\\n\\tprivate System.Collections.IEnumerator AdvancementProcess()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic System.Collections.IEnumerator CheckAllLastWeeksFixturesArePlayed(DateTime today)\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tpublic System.Collections.IEnumerator CheckAllLastMonthsFixturesArePlayed(DateTime today)\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n\\tprivate System.Collections.IEnumerator CheckAllSeasonsFixturesArePlayed()\\n\\t{\\n\\t\\treturn null;\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/MatchEngine.cs", "public class MatchEngine\\n{\\n\\tpublic bool QuickSimFixture(object fixture, bool forceLoss, bool forceDebugSkip, bool simmingMissedFixture)\\n\\t{\\n\\t\\treturn false;\\n\\t}\\n\\n\\tpublic void SwitchPossession(object newPlayer, byte x, byte y, bool counterattack)\\n\\t{\\n\\t}\\n\\n\\tprivate void GoalScored(object scorer, int shotType)\\n\\t{\\n\\t}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/FormationManager.cs", "public static class FormationManager\\n{\\n\\tpublic static int GetPosForPitchCoord(object loc)\\n\\t{\\n\\t\\treturn 0;\\n\\t}\\n}\\n");
        return new Response(null, { status: 302 });
      default:
        return new Response(null, { status: 404 });
    }
  },
});
console.log("Now listening on: " + server.url);
`);
const unity = join(root, "fake-unity");
await Bun.write(unity, `#!/usr/bin/env bun
if (Bun.argv.includes("-version")) {
  console.log("6000.0.63f1");
} else {
  const fail = (why) => { console.error("FAKEUNITY FAIL: " + why); process.exit(7); };
  const project = Bun.argv[Bun.argv.indexOf("-projectPath") + 1];
  const script = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/__JobReflectionRegistrationOutput__1.cs").text();
  if (script.includes("DOTSCompilerGenerated") || !(await Bun.file(project + "/Assets/Editor/Fcm26LocalBuild.cs").exists())) fail("dots/helper");
  const scene = await Bun.file(project + "/Assets/Scenes/Main.unity").text();
  if (await Bun.file(project + "/Assets/MonoBehaviour/MonoBehaviour_1.asset").exists() || scene.includes("22222222222222222222222222222222")) fail("cycle");
  const manifest = JSON.parse(await Bun.file(project + "/Packages/manifest.json").text());
  if (manifest.dependencies["com.unity.ugui"] !== "2.0.0" || await Bun.file(project + "/Assets/Plugins/UnityEngine.UI.dll").exists()) fail("manifest/dll");
  if (scene.includes("d3e719b59ab71ba3f6b398058c866280") || !scene.includes("fe87c0e1cc204ed48ad3b37840f39efc")) fail("rebind");
  const tweener = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/Tweener.cs").text();
  if (tweener.includes("STUB_TWEENER") || !tweener.includes("Sinusoidal_EaseInOut")) fail("tweener patch: " + tweener.slice(0, 80));
  const transition = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/Transition.cs").text();
  if (transition.includes("STUB_TRANSITION") || !transition.includes("UpdateTransition")) fail("transition patch");
  const tm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/TransitionManager.cs").text();
  if (tm.includes("STUB_TM") || !tm.includes("PlayTransition")) fail("transitionmanager patch");
  const bp = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/BasePanel.cs").text();
  if (bp.includes("STUB_BP") || !bp.includes("BringInCompleteEvent")) fail("basepanel patch");
  const pg = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/PanelGroup.cs").text();
  if (pg.includes("STUB_PG") || !pg.includes("ShowPanel")) fail("panelgroup patch");
  const ui = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/UIManager.cs").text();
  if (ui.includes("STUB_UI") || !ui.includes("UnlockDelay")) fail("uimanager patch");
  const pm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/PanelManager.cs").text();
  if (!pm.includes("SetParentGroup")) fail("panelmanager awake patch");
  if (!pm.includes("GoToLoginPanel") || !pm.includes("FindObjectOfType<LoginPanel>")) fail("panelmanager gotologin patch");
  const lp = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/LoginPanel.cs").text();
  if (lp.includes("STUB_LOGINPANEL") || !lp.includes("SkipLogin")) fail("loginpanel patch");
  const pp = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/ProcessingPanel.cs").text();
  if (pp.includes("STUB_PROCESSINGPANEL") || !pp.includes("StageUpdated")) fail("processingpanel patch");
  const cb = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/CSDButton.cs").text();
  if (cb.includes("STUB_CSDBUTTON") || !cb.includes("AttachParentCanvas")) fail("csdbutton patch");
  const fu = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/FontUtility.cs").text();
  if (fu.includes("STUB_FONTUTILITY") || !fu.includes("SetupFont")) fail("fontutility patch");
  const dm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/DataManager.cs").text();
  if (!dm.includes("return _instance;") || !dm.includes("StartCoroutine(Login())")) fail("datamanager patches");
  const lsg = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/LoadSaveGamePanel.cs").text();
  if (!lsg.includes("DoesLocalSaveExist(1, OnLocalSaveExists")) fail("loadsavegamepanel bringin patch");
  if (!lsg.includes("selectDataSetPanel.SetSaveSlot")) fail("loadsavegamepanel onstartnewgame patch");
  const sds = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/SelectDataSetPanel.cs").text();
  if (!sds.includes("saveSlot = selectedSaveSlot")) fail("selectdatasetpanel patch");
  const hs = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/HomeScreen_Panel.cs").text();
  if (!hs.includes("base.BringIn(calledByManager)")) fail("homescreen bringin patch");
  if (!hs.includes("GameController.Instance.Advance()")) fail("homescreen advance patch");
  const pl = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/Player.cs").text();
  const dtm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/DateManager.cs").text();
  if (!pl.includes("today.DayOfYear < _dob.DayOfYear")) fail("player getage patch");
  if (!pl.includes("PlayingPosition.CAM")) fail("player getbestposition patch");
  if (!pl.includes("0.0065f")) fail("player ratingforlocation patch");
  if (!pl.includes("GetRatingForPositionFromStats(_position")) fail("player getpotential patch");
  if (!pl.includes("10000000f")) fail("player marketvaluation patch");
  if (!pl.includes("SquadStatus.Prospects")) fail("player genericvaluation patch");
  if (!pl.includes("def * 1.06f < atk")) fail("player bestfromstats patch");
  const me = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/MatchEngine.cs").text();
  if (!me.includes("return _matchPaused > 0;")) fail("matchengine quicksim patch");
  if (!me.includes("momentumByPlayStyle")) fail("matchengine switchpossession patch");
  if (!me.includes("_awayPenalties++")) fail("matchengine goalscored patch");
  const fm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/FormationManager.cs").text();
  if (!fm.includes("PlayingPosition.CDM")) fail("formationmanager getpos patch");
  if (!dtm.includes("return gameDate;")) fail("datemanager getdate patch");
  const fc = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/FinanceController.cs").text();
  if (!fc.includes("return divisor == 0 ? 0 : _wageBudget / divisor;")) fail("finance getaveragewage patch");
  if (!fc.includes("200000f")) fail("finance getaveragewageforvaluations patch");
  if (process.env.FAIL_BUILD) process.exit(8);
  await Bun.write(process.env.FCM26_LINUX_PLAYER, "synthetic player");
}
`);
await chmod(ripper, 0o755);
await chmod(unity, 0o755);

async function run(args: string[], env: Record<string, string> = {}) {
  const process = Bun.spawn([Bun.which("bun")!, join(tools, "rebuild.ts"), ...args], {
    env: { ...Bun.env, ASSETRIPPER: ripper, UNITY: unity, ...env },
    stdout: "pipe", stderr: "pipe",
  });
  const [code, stdout, stderr] = await Promise.all([
    process.exited, new Response(process.stdout).text(), new Response(process.stderr).text(),
  ]);
  return { code, stdout, stderr };
}

test("exports an XAPK and builds an APK in separate runs", async () => {
  const xapk = join(root, "com jogo.xapk");
  const apk = join(root, "com jogo.apk");
  await Bun.write(xapk, "synthetic");
  await Bun.write(apk, "synthetic");

  const exported = await run(["--export-only", xapk]);
  expect(exported.code).toBe(0);
  const project = exported.stdout.match(/^Projeto exportado: (.+)$/m)![1];
  expect(await Bun.file(join(project, "ProjectSettings/ProjectVersion.txt")).exists()).toBe(true);

  const built = await run([apk]);
  expect(built.code).toBe(0);
  expect(built.stdout).toContain("Ciclos de cena: 1 encontrados, 1 inlineados, 0 restantes.");
  expect(built.stdout).toContain("Scripts uGUI religados ao pacote: 1 referências.");
  expect(built.stdout).toContain("Patch de script aplicado: Tweener.cs");
  expect(built.stdout).toContain("Patch de script aplicado: Transition.cs");
  expect(built.stdout).toContain("Patch de script aplicado: TransitionManager.cs");
  expect(built.stdout).toContain("Patch de script aplicado: BasePanel.cs");
  expect(built.stdout).toContain("Patch de script aplicado: PanelGroup.cs");
  expect(built.stdout).toContain("Patch de script aplicado: UIManager.cs");
  expect(built.stdout).toContain("Patch de script aplicado: LoginPanel.cs");
  expect(built.stdout).toContain("Patch de script aplicado: ProcessingPanel.cs");
  expect(built.stdout).toContain("Patch de script aplicado: CSDButton.cs");
  expect(built.stdout).toContain("Patch de script aplicado: FontUtility.cs");
  expect(built.stdout).toContain("Corpo de método aplicado: PanelManager.Awake");
  expect(built.stdout).toContain("Corpo de método aplicado: PanelManager.GoToLoginPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.Awake");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.Login");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.LoadData1");
  expect(built.stdout).toContain("Corpo de método aplicado: FixtureManager.LoadFixtures");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.CopyFilesToPersistentDataPath");
  expect(built.stdout).toContain("Datasets copiados para StreamingAssets: 0 arquivos.");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.Instance.get");
  expect(built.stdout).toContain("Corpo de método aplicado: CloudDataManager.ReadyForLogin");
  expect(built.stdout).toContain("Corpo de método aplicado: LoadSaveGamePanel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: LoadSaveGamePanel.ActivePanelUpdate");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.DoesLocalSaveExist");
  expect(built.stdout).toContain("Corpo de método aplicado: LoadSaveGamePanel.OnStartNewGame");
  expect(built.stdout).toContain("Corpo de método aplicado: SelectDataSetPanel.OnStartNewGame");
  expect(built.stdout).toContain("Corpo de método aplicado: SelectDataSetPanel.ActivePanelUpdate");
  expect(built.stdout).toContain("Corpo de método aplicado: SettingsPanel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: SettingsPanel.OnTwitter");
  expect(built.stdout).toContain("Corpo de método aplicado: LoginPanelEmail.BackPressed");
  expect(built.stdout).toContain("Corpo de método aplicado: LoginPanelEmail.LoginPressed");
  expect(built.stdout).toContain("Corpo de método aplicado: CreateAccountPanel.BackPressed");
  expect(built.stdout).toContain("Corpo de método aplicado: CreateAccountPanel.CreateAccountPressed");
  expect(built.stdout).toContain("Corpo de método aplicado: PanelManager.GoToHomeScreenPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: HomeScreen_Panel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.PostLogin");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.AdvanceDate");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.GetMyClub");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.Initialise");
  expect(built.stdout).toContain("Corpo de método aplicado: FacilitiesSnapshot.RefeshPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: FacilitiesSnapshot.OnEnable");
  expect(built.stdout).toContain("Corpo de método aplicado: Utils.ToLongDateString");
  expect(built.stdout).toContain("Corpo de método aplicado: Utils.RoundToShortFigure");
  expect(built.stdout).toContain("Corpo de método aplicado: DateManager.GetDayIndex");
  expect(built.stdout).toContain("Corpo de método aplicado: HomeScreen_Panel.AdvancePressed");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.Create");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetAge");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetBestPosition");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetRatingForLocationFromStats");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetRatingForPositionFromStats");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetPotential");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetBestPositionFromStats");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetRoundedOverallRating");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.IsStarPlayer");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetGenericMarketValuation");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetGenericPlayerValuation");
  expect(built.stdout).toContain("Corpo de método aplicado: MatchEngine.QuickSimFixture");
  expect(built.stdout).toContain("Corpo de método aplicado: MatchEngine.SwitchPossession");
  expect(built.stdout).toContain("Corpo de método aplicado: MatchEngine.GoalScored");
  expect(built.stdout).toContain("Corpo de método aplicado: FormationManager.GetPosForPitchCoord");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: Player.GetDobIndex");
  expect(built.stdout).toContain("Corpo de método aplicado: PlayerSeasonStats.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PlayerCareerStats.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: DateManager.GetDate");
  expect(built.stdout).toContain("Corpo de método aplicado: Club.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: Club.GetClubRating");
  expect(built.stdout).toContain("Corpo de método aplicado: Club.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: ClubHistoryStats.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: Staff.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: StaffCareerStats.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: FinanceController.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: FinanceController.GetAverageWage");
  expect(built.stdout).toContain("Corpo de método aplicado: FinanceController.GetAverageWageForValuations");
  expect(built.stdout).toContain("Corpo de método aplicado: FinancialSnapshotPanel.RefreshPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: LeagueSnapshotPanel.RefreshPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: FansSnapshotPanel.RefreshPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: FansSnapshotPanel.GetFansConfidenceInYou");
  expect(built.stdout).toContain("Corpo de método aplicado: FansSnapshotPanel.GetFansConfidenceInManager");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectDirectorChairman");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectManager");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectManagerChooseAnyClub");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectManagerCareer");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectDirectorChooseAnyClub");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnSelectDirectorCareer");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnFTM");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnFCM");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDUser.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDUser.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDUser..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: DateManager.SetDate");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SaveGame");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SaveUserBinary");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SaveClassObjectList");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SavePlayerListBinary");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SaveStaffListBinary");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.SaveClubListBinary");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.UpdateGlobalFilePath");
  expect(built.stdout).toContain("Corpo de método aplicado: HomeScreen_Panel.OnSaveGame");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.SetClub");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.Advance");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.StartAdvance");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.StopAdvance");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.AdvancementProcess");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.CheckAllLastWeeksFixturesArePlayed");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.CheckAllLastMonthsFixturesArePlayed");
  expect(built.stdout).toContain("Corpo de método aplicado: GameController.CheckAllSeasonsFixturesArePlayed");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.SelectClub");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.PopulateJobsList");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.CreateJobEntries");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.ClearPreviousJobs");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.BringInCompleteEvent");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.BringInCompleteEvent");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.PopulateJobsList");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.CreateJobEntries");
  expect(built.stdout).toContain("Corpo de método aplicado: JobsScreen_Panel.ClearPreviousJobs");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.GetToggle");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.UpdateButton");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.SetTeam");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.GetTeam");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.SetParentPanel");
  expect(built.stdout).toContain("Corpo de método aplicado: JobButton.OnToggle");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMoraleData.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMoraleData.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMoraleData..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: ConstructionJob.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: ConstructionJob.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: ConstructionJob.Expedite");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractAgreement.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractAgreement.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractManager.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractManager.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreement.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreement.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreementManager.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreementManager.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TargetsController.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TargetsController.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TargetsController..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: FanbaseCampaignController.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: FanbaseCampaignController.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CompetitionHistoryManager.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CompetitionHistoryManager.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CompetitionHistoryManager.InitialiseLeagueWinners");
  expect(built.stdout).toContain("Corpo de método aplicado: CompetitionHistoryManager.InitialiseCupWinners");
  expect(built.stdout).toContain("Corpo de método aplicado: CompetitionHistoryManager.SetupHistoryForNewGame");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreementManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: PreContractManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanAgreementManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMessageData.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMessageData.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: UserMessageData..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryEntry.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryEntry.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryEntry..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryManager.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: DiaryManager.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CurrentTarget.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CurrentTarget.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PrimaryTarget.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: PrimaryTarget.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: WeeklyTarget.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: WeeklyTarget.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TargetRecord.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TargetRecord.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: WeeklyTargetsController.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: WeeklyTargetsController.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: WeeklyTargetsController..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: NewspaperData.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: NewspaperData.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: SponorshipOffer.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: SponorshipOffer.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDAchievement.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDAchievement.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormation.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormation.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormation..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormationManager.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormationManager.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: CustomFormationManager..ctor");
  expect(built.stdout).toContain("Corpo de método aplicado: StartScreenPanel.Start");
  expect(built.stdout).toContain("Corpo de método aplicado: StartScreenPanel.StartNewGame");
  expect(built.stdout).toContain("Corpo de método aplicado: AvatarCreationPanel_3D.StartNewGame");
  expect(built.stdout).toContain("Corpo de método aplicado: AvatarCreationPanel_3D.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: UserCreation.Awake");
  expect(built.stdout).toContain("Corpo de método aplicado: AvatarCreationPanel_3D.Update");
  expect(built.stdout).toContain("Corpo de método aplicado: AvatarCreationPanel_3D.CanProceeed");
  expect(built.stdout).toContain("Corpo de método aplicado: UserCreation.CreateUser");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: RoleSelectionPanel.OnBadgeChanged");
  expect(built.stdout).toContain("Corpo de método aplicado: CareerOptionsPanel.BringIn");
  expect(built.stdout).toContain("Corpo de método aplicado: CareerOptionsPanel.OnBadgeChanged");
  expect(built.stdout).toContain("Corpo de método aplicado: CSDUser.GetFormalName");
  expect(built.stdout).toContain("Corpo de método aplicado: TopScorerInfo.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: TopScorerInfo.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: MonthlyLeagueAwards.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: MonthlyLeagueAwards.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanedPlayerMatchStats.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanedPlayerMatchStats.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanedPlayerData.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanedPlayerData.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanOffer.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: LoanOffer.Deserialize");
  expect(built.stdout).toContain("Corpo de método aplicado: ClubRecord.Serialize");
  expect(built.stdout).toContain("Corpo de método aplicado: ClubRecord.Deserialize");
  const player = built.stdout.match(/^Player Linux: (.+)$/m)![1];
  expect(await Bun.file(player).text()).toBe("synthetic player");
  expect(player).not.toContain(project.split("/export/")[0]);
});

test("rejects invalid input and propagates a Unity build failure", async () => {
  expect((await run(["game.zip"])).code).toBe(1);
  const apk = join(root, "failure.apk");
  await Bun.write(apk, "synthetic");
  const failed = await run([apk], { FAIL_BUILD: "1" });
  expect(failed.code).toBe(1);
  expect(failed.stderr).toContain("Build Linux falhou (Unity: 8)");
});
