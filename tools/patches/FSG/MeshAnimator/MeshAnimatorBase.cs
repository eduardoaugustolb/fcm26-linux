using System;
using System.Collections.Generic;
using UnityEngine;

namespace FSG.MeshAnimator
{
	[RequireComponent(typeof(MeshFilter))]
	public abstract class MeshAnimatorBase : MonoBehaviour, IMeshAnimator
	{
		[Serializable]
		public struct MeshAnimatorLODLevel
		{
			public int fps;
			public float distance;
			[NonSerialized]
			public float distanceSquared;
		}

		public Mesh baseMesh;
		public float speed = 1f;
		public bool updateWhenOffscreen;
		public bool playAutomatically = true;
		public bool resetOnEnable;
		public GameObject eventReciever;
		public int FPS = 30;
		public bool skipLastLoopFrame;
		public int currentFrame;
		public Transform LODCamera;
		public MeshAnimatorLODLevel[] LODLevels;
		[HideInInspector] public float nextTick;
		[HideInInspector] public MeshFilter meshFilter;
		[HideInInspector] public MeshRenderer meshRenderer;
		[HideInInspector] public MeshAnimationBase currentAnimation;

		protected int currentAnimIndex;
		protected bool isVisible = true;
		protected float lastFrameTime;
		protected bool isPaused;
		protected float currentAnimTime;
		protected Queue<string> queuedAnims;
		protected int currentLodLevel;
		protected Transform mTransform;
		protected Dictionary<string, Transform> childMap;
		protected bool initialized;
		protected int previousEventFrame = -1;
		protected bool hasExposedTransforms;
		protected bool hasLODCamera;
		protected float nextLODCheck;
		protected int animationCount;
		protected ExposedTransformCrossfade exposedTransformCrossfade;

		public abstract IMeshAnimation defaultAnimation { get; set; }
		public abstract IMeshAnimation[] animations { get; }
		public Action<string> OnAnimationFinished { get; set; }
		public Action OnFrameUpdated { get; set; }
		public Action<bool> OnVisibilityChanged { get; set; }

		public MeshRenderer MeshRenderer
		{
			get
			{
				if (meshRenderer == null) meshRenderer = GetComponent<MeshRenderer>();
				return meshRenderer;
			}
		}

		public MeshFilter MeshFilter
		{
			get
			{
				if (meshFilter == null) meshFilter = GetComponent<MeshFilter>();
				return meshFilter;
			}
		}

		public IMeshAnimation[] Animations => animations;
		public float NextTick => nextTick;

		protected virtual void Start()
		{
			mTransform = transform;
			if (meshFilter == null) meshFilter = GetComponent<MeshFilter>();
			if (meshRenderer == null) meshRenderer = GetComponent<MeshRenderer>();
			if (baseMesh == null && meshFilter != null) baseMesh = meshFilter.sharedMesh;
			hasLODCamera = LODCamera != null;
			if (LODLevels != null)
			{
				for (int i = 0; i < LODLevels.Length; i++)
					LODLevels[i].distanceSquared = LODLevels[i].distance * LODLevels[i].distance;
			}
			IMeshAnimation[] anims = animations;
			animationCount = anims != null ? anims.Length : 0;
			if (currentAnimation == null && defaultAnimation is MeshAnimationBase def)
			{
				currentAnimation = def;
				OnCurrentAnimationChanged(def);
			}
			initialized = true;
			if (playAutomatically && currentAnimation != null)
			{
				isPaused = false;
				lastFrameTime = Time.time;
				Play();
			}
		}

		private void OnBecameVisible()
		{
			isVisible = true;
			OnVisibilityChanged?.Invoke(true);
		}

		private void OnBecameInvisible()
		{
			isVisible = false;
			OnVisibilityChanged?.Invoke(false);
		}

		protected virtual void OnEnable()
		{
			if (resetOnEnable) RestartAnim();
			if (Application.isPlaying) MeshAnimatorManager.AddAnimator(this);
		}

		protected virtual void OnDisable()
		{
			if (Application.isPlaying) MeshAnimatorManager.RemoveAnimator(this);
		}

		protected virtual void OnDestroy()
		{
			if (Application.isPlaying) MeshAnimatorManager.RemoveAnimator(this);
			ReturnCrossfadeToPool(true);
		}

		protected virtual void AddMeshCount(Dictionary<Mesh, int> counter)
		{
			if (counter == null || baseMesh == null) return;
			counter.TryGetValue(baseMesh, out int c);
			counter[baseMesh] = c + 1;
		}

		protected virtual void RemoveMeshCount(Dictionary<Mesh, int> counter)
		{
			if (counter == null || baseMesh == null) return;
			if (counter.TryGetValue(baseMesh, out int c))
			{
				if (c <= 1) counter.Remove(baseMesh);
				else counter[baseMesh] = c - 1;
			}
		}

		private void FireAnimationEvents(IMeshAnimation meshAnimation, float totalSpeed, bool finished)
		{
			if (eventReciever == null || meshAnimation == null || meshAnimation.Events == null || meshAnimation.Events.Length == 0)
				return;
			if (previousEventFrame == currentFrame && !finished) return;
			meshAnimation.FireEvents(eventReciever, currentFrame);
			previousEventFrame = currentFrame;
		}

		private Matrix4x4 MatrixLerp(Matrix4x4 from, Matrix4x4 to, float time)
		{
			Matrix4x4 result = default;
			for (int i = 0; i < 16; i++) result[i] = Mathf.Lerp(from[i], to[i], time);
			return result;
		}

		protected virtual bool UpdateExposedTransformCrossfade(int previousFrame) => false;
		protected virtual bool DisplayFrame(int previousFrame) => true;

		protected virtual void OnAnimationCompleted(bool stopUpdate)
		{
			string finishedName = currentAnimation != null ? currentAnimation.AnimationName : null;
			if (queuedAnims != null && queuedAnims.Count > 0) Play(queuedAnims.Dequeue());
			else if (stopUpdate) isPaused = true;
			OnAnimationFinished?.Invoke(finishedName);
		}

		protected virtual bool StartCrossfade(int index, float speed) => false;
		protected virtual void ReturnCrossfadeToPool(bool destroying) { }
		protected abstract void OnCurrentAnimationChanged(IMeshAnimation meshAnimation);

		protected void GetAnimationStartData(MeshAnimationBase meshAnimationBase, out int frame, out float time)
		{
			frame = 0;
			time = 0f;
			if (meshAnimationBase == null) return;
			if (speed * meshAnimationBase.playbackSpeed < 0f)
			{
				frame = Mathf.Max(0, meshAnimationBase.TotalFrames - 1);
				time = meshAnimationBase.length;
			}
		}

		public abstract void SetAnimations(IMeshAnimation[] meshAnimations);
		public abstract void StoreAdditionalMeshData(Mesh mesh);

		public void UpdateTick(float time)
		{
			if (!initialized || isPaused || currentAnimation == null || (!isVisible && !updateWhenOffscreen))
			{
				nextTick = time + 0.1f;
				return;
			}
			int targetFps = FPS > 0 ? FPS : 30;
			if (hasLODCamera && LODLevels != null && LODLevels.Length > 0 && time >= nextLODCheck)
			{
				nextLODCheck = time + 0.2f;
				float sqrDist = (mTransform.position - LODCamera.position).sqrMagnitude;
				for (int i = 0; i < LODLevels.Length; i++)
				{
					if (sqrDist >= LODLevels[i].distanceSquared)
					{
						currentLodLevel = i;
						if (LODLevels[i].fps > 0) targetFps = LODLevels[i].fps;
					}
				}
			}
			float dt = lastFrameTime > 0f ? Mathf.Max(0f, time - lastFrameTime) : (1f / targetFps);
			lastFrameTime = time;
			nextTick = time + (1f / Mathf.Max(1, targetFps));
			float totalSpeed = speed * currentAnimation.playbackSpeed;
			float len = currentAnimation.length;
			int totalFrames = currentAnimation.TotalFrames;
			if (len <= 0f || totalFrames <= 0) return;
			int prevFrame = currentFrame;
			currentAnimTime += dt * totalSpeed;
			bool finished = false;
			if (currentAnimation.IsLoopingWrapMode)
			{
				if (currentAnimTime >= len) { currentAnimTime %= len; finished = true; }
				else if (currentAnimTime < 0f) { currentAnimTime = len + (currentAnimTime % len); finished = true; }
			}
			else if (currentAnimTime >= len) { currentAnimTime = len; finished = true; }
			else if (currentAnimTime < 0f) { currentAnimTime = 0f; finished = true; }
			int maxFrame = skipLastLoopFrame && totalFrames > 1 ? totalFrames - 2 : totalFrames - 1;
			currentFrame = Mathf.Clamp(Mathf.FloorToInt((currentAnimTime / len) * totalFrames), 0, maxFrame);
			if (DisplayFrame(prevFrame))
			{
				FireAnimationEvents(currentAnimation, totalSpeed, finished);
				OnFrameUpdated?.Invoke();
			}
			if (finished) OnAnimationCompleted(!currentAnimation.IsLoopingWrapMode);
		}

		public virtual void Play()
		{
			isPaused = false;
			lastFrameTime = Time.time;
		}

		public virtual void Play(string animationName, float normalizedTime = -1f)
		{
			IMeshAnimation[] anims = animations;
			if (anims == null) return;
			for (int i = 0; i < anims.Length; i++)
			{
				if (anims[i] != null && anims[i].IsName(animationName))
				{
					Play(i);
					if (normalizedTime >= 0f) SetTimeNormalized(normalizedTime, true);
					return;
				}
			}
		}

		public virtual void Play(int index)
		{
			IMeshAnimation[] anims = animations;
			if (anims == null || index < 0 || index >= anims.Length) return;
			if (anims[index] is MeshAnimationBase anim)
			{
				currentAnimIndex = index;
				currentAnimation = anim;
				previousEventFrame = -1;
				GetAnimationStartData(anim, out currentFrame, out currentAnimTime);
				isPaused = false;
				lastFrameTime = Time.time;
				OnCurrentAnimationChanged(anim);
			}
		}

		public void PlayRandom(params string[] animationNames)
		{
			if (animationNames == null || animationNames.Length == 0) return;
			Play(animationNames[UnityEngine.Random.Range(0, animationNames.Length)]);
		}

		public void PlayQueued(string animationName)
		{
			if (queuedAnims == null) queuedAnims = new Queue<string>();
			queuedAnims.Enqueue(animationName);
		}

		public virtual void Pause() => isPaused = true;

		public virtual void RestartAnim()
		{
			if (currentAnimation != null) GetAnimationStartData(currentAnimation, out currentFrame, out currentAnimTime);
			previousEventFrame = -1;
			isPaused = false;
			lastFrameTime = Time.time;
		}

		public void Crossfade(int index) => Crossfade(index, 0.2f);
		public void Crossfade(string animationName) => Crossfade(animationName, 0.2f);
		public abstract void Crossfade(int index, float speed);

		public void Crossfade(string animationName, float speed)
		{
			IMeshAnimation[] anims = animations;
			if (anims == null) return;
			for (int i = 0; i < anims.Length; i++)
			{
				if (anims[i] != null && anims[i].IsName(animationName))
				{
					Crossfade(i, speed);
					return;
				}
			}
		}

		public abstract void PrepopulateCrossfadePool(int count);

		public virtual void SetTime(float time, bool instantUpdate = false)
		{
			if (currentAnimation == null) return;
			float len = Mathf.Max(0.0001f, currentAnimation.length);
			currentAnimTime = Mathf.Clamp(time, 0f, len);
			int totalFrames = currentAnimation.TotalFrames;
			if (totalFrames > 0)
				currentFrame = Mathf.Clamp(Mathf.FloorToInt((currentAnimTime / len) * totalFrames), 0, totalFrames - 1);
			if (instantUpdate) DisplayFrame(currentFrame);
		}

		public virtual void SetTimeNormalized(float time, bool instantUpdate = false)
		{
			if (currentAnimation != null) SetTime(Mathf.Clamp01(time) * currentAnimation.length, instantUpdate);
		}

		public IMeshAnimation GetClip(string animationName)
		{
			IMeshAnimation[] anims = animations;
			if (anims == null) return null;
			for (int i = 0; i < anims.Length; i++)
				if (anims[i] != null && anims[i].IsName(animationName)) return anims[i];
			return null;
		}

		public void DisplayFrame(int frame, MeshRenderer meshRenderer)
		{
			this.meshRenderer = meshRenderer;
			currentFrame = frame;
			DisplayFrame(frame);
		}

		public bool IsPlaying() => !isPaused && currentAnimation != null;
	}
}
