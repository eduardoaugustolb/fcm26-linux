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

        // Mobile framing decision (M2.3, documented in
        // docs/UNITY_REBUILD_PLAN.md): the canvas is authored for a portrait
        // phone reference resolution (524x1136, match-height). The default
        // Linux window therefore stays portrait 540x1170 instead of
        // stretching to a desktop monitor. Landscape validation (1280x720)
        // showed the primary buttons remain visible but portrait hitboxes
        // do not map reliably, so landscape is opt-in only via
        // FCM26_WINDOW_WIDTH / FCM26_WINDOW_HEIGHT overrides.
        PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
        PlayerSettings.defaultScreenWidth = WindowSize("FCM26_WINDOW_WIDTH", 540);
        PlayerSettings.defaultScreenHeight = WindowSize("FCM26_WINDOW_HEIGHT", 1170);
        PlayerSettings.allowFullscreenSwitch = false;

        Directory.CreateDirectory(Path.GetDirectoryName(output));
        BuildReport report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = scenes,
            locationPathName = output,
            target = BuildTarget.StandaloneLinux64,
            options = Environment.GetEnvironmentVariable("FCM26_BUILD_CLEAN") == "1"
                ? BuildOptions.CleanBuildCache : BuildOptions.None
        });
        if (report.summary.result != BuildResult.Succeeded)
            throw new BuildFailedException($"Linux build failed ({report.summary.result}).");

        string receipt = Environment.GetEnvironmentVariable("FCM26_BUILD_RECEIPT");
        if (!string.IsNullOrEmpty(receipt))
            File.WriteAllLines(receipt, report.steps.Select(step =>
                $"{step.duration.TotalMilliseconds:F0} ms {step.name}"));
    }

    private static int WindowSize(string name, int fallback)
    {
        string value = Environment.GetEnvironmentVariable(name);
        if (string.IsNullOrEmpty(value))
            return fallback;
        if (!int.TryParse(value, out int parsed) || parsed <= 0)
            throw new BuildFailedException($"{name} must be a positive integer, got '{value}'.");
        return parsed;
    }
}
