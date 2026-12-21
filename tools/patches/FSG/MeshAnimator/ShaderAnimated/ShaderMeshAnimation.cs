using System;
using UnityEngine;

namespace FSG.MeshAnimator.ShaderAnimated
{
	[Serializable]
	public class ShaderMeshAnimation : MeshAnimationBase
	{
		[HideInInspector]
		public MeshFrameDataBase[] frameData;

		[HideInInspector]
		public Texture2D[] textures;

		[HideInInspector]
		public Vector3 animScalar;

		[HideInInspector]
		public Vector2Int textureSize;

		[HideInInspector]
		public int textureCount;

		public override MeshFrameDataBase[] Frames => frameData;

		public override int TotalFrames => frameData != null ? frameData.Length : 0;

		public override MeshFrameDataBase GetNearestFrame(int frame)
		{
			if (frameData == null || frameData.Length == 0)
				return null;
			return frameData[Mathf.Clamp(frame, 0, frameData.Length - 1)];
		}

		public override void DisplayFrame(IMeshAnimator meshAnimator, int frame, int previousFrame)
		{
		}

		public override void GenerateFrame(Mesh baseMesh, int frame)
		{
		}

		public override void GenerateFrames(Mesh baseMesh)
		{
		}

		public override void Reset()
		{
			frameData = null;
			textures = null;
			textureCount = 0;
		}

		public override void SetFrameData(int frame, MeshFrameDataBase frameData)
		{
			if (this.frameData != null && frame >= 0 && frame < this.frameData.Length)
				this.frameData[frame] = frameData;
		}

		public override void SetFrameData(MeshFrameDataBase[] frameData)
		{
			this.frameData = frameData;
		}
	}
}
