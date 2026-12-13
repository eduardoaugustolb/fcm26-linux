using System;
using System.IO;
using System.Linq;
using UnityEngine;
using UnityEditor;
using UnityEditor.Build;
using UnityEditor.Build.Reporting;

public static class Fcm26LocalBuild
{
    public static void Build()
    {
        string output = Environment.GetEnvironmentVariable("FCM26_LINUX_PLAYER");
        if (string.IsNullOrEmpty(output))
            throw new BuildFailedException("FCM26_LINUX_PLAYER is required.");

        string[] scenes = EditorBuildSettings.scenes.Where(scene => scene.enabled)
            .Select(scene => scene.path).ToArray();
        if (scenes.Length == 0)
            throw new BuildFailedException("No enabled scenes in Editor Build Settings.");

        // Interim mobile framing: the StartUp canvas is authored for a portrait
        // phone reference resolution (524x1136, match-height). Until the
        // responsiveness phase lands, run the Linux player in a fixed
        // portrait window with the same aspect instead of stretching to the
        // desktop monitor.
        PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
        PlayerSettings.defaultScreenWidth = 540;
        PlayerSettings.defaultScreenHeight = 1170;
        PlayerSettings.allowFullscreenSwitch = false;

        Directory.CreateDirectory(Path.GetDirectoryName(output));
        BuildReport report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = scenes,
            locationPathName = output,
            target = BuildTarget.StandaloneLinux64,
            options = BuildOptions.None
        });
        if (report.summary.result != BuildResult.Succeeded)
            throw new BuildFailedException($"Linux build failed ({report.summary.result}).");
    }
}
