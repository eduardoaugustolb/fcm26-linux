using System;
using System.IO;
using System.Linq;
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
