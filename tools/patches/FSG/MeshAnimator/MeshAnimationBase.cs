using System;
using UnityEngine;

namespace FSG.MeshAnimator
{
	[Serializable]
	public abstract class MeshAnimationBase : ScriptableObject, IMeshAnimation
	{
		public string animationName;

		public float playbackSpeed = 1f;

		public WrapMode wrapMode = WrapMode.Loop;

		public MeshAnimationEvent[] events;

		public float length;

		[HideInInspector]
		public int frameSkip = 1;

		[HideInInspector]
		public RootMotionMode rootMotionMode;

		[HideInInspector]
		public string[] exposedTransforms;

		[HideInInspector]
		public int vertexCount;

		[HideInInspector]
		public int Mode { get; set; }

		public string AnimationName => animationName;

		public string[] ExposedTransforms => exposedTransforms;

		public abstract MeshFrameDataBase[] Frames { get; }

		public MeshAnimationEvent[] Events => events;

		public abstract int TotalFrames { get; }

		public float PlaybackSpeed => playbackSpeed;

		public float Length => length;

		public WrapMode WrapMode => wrapMode;

		public bool IsLoopingWrapMode => wrapMode == WrapMode.Loop || wrapMode == WrapMode.PingPong;

		public RootMotionMode RootMotionMode => rootMotionMode;

		public int FrameSkip => frameSkip;

		public int VertexCount => vertexCount;

		protected virtual void OnEnable()
		{
		}

		public void FireEvents(GameObject eventReciever, int frame)
		{
			if (eventReciever == null || events == null)
				return;
			for (int i = 0; i < events.Length; i++)
			{
				MeshAnimationEvent ev = events[i];
				if (ev != null && ev.frame == frame)
					ev.FireEvent(eventReciever);
			}
		}

		public bool IsName(string animationName)
		{
			return string.Equals(this.animationName, animationName, StringComparison.Ordinal);
		}

		public virtual MeshFrameDataBase GetNearestFrame(int frame)
		{
			MeshFrameDataBase[] frames = Frames;
			if (frames == null || frames.Length == 0)
				return null;
			int idx = Mathf.Clamp(frame / Mathf.Max(1, frameSkip), 0, frames.Length - 1);
			return frames[idx];
		}

		public float GetInterpolatingFrames(int frame, out MeshFrameDataBase previousFrame, out MeshFrameDataBase nextFrame)
		{
			MeshFrameDataBase[] frames = Frames;
			if (frames == null || frames.Length == 0)
			{
				previousFrame = null;
				nextFrame = null;
				return 0f;
			}
			int skip = Mathf.Max(1, frameSkip);
			int prevIdx = Mathf.Clamp(frame / skip, 0, frames.Length - 1);
			int nextIdx = Mathf.Clamp(prevIdx + 1, 0, frames.Length - 1);
			previousFrame = frames[prevIdx];
			nextFrame = frames[nextIdx];
			if (skip == 1)
				return 0f;
			return (float)(frame - prevIdx * skip) / (float)skip;
		}

		public abstract void SetFrameData(int frame, MeshFrameDataBase frameData);

		public abstract void SetFrameData(MeshFrameDataBase[] frameData);

		public abstract void DisplayFrame(IMeshAnimator meshAnimator, int frame, int previousFrame);

		public abstract void GenerateFrame(Mesh baseMesh, int frame);

		public abstract void GenerateFrames(Mesh baseMesh);

		public abstract void Reset();

		private void OnValidate()
		{
			if (frameSkip < 1)
				frameSkip = 1;
		}
	}
}
