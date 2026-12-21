using System.Collections.Generic;
using UnityEngine;

namespace FSG.MeshAnimator.ShaderAnimated
{
	[AddComponentMenu("Mesh Animator/GPU Shader Animated")]
	[RequireComponent(typeof(MeshFilter))]
	[ExecuteInEditMode]
	public class ShaderMeshAnimator : MeshAnimatorBase
	{
		private static readonly int _animTimeProp = Shader.PropertyToID("_AnimTimeInfo");

		private static readonly int _unityTimeProp = Shader.PropertyToID("_Time");

		private static readonly int _animInfoProp = Shader.PropertyToID("_AnimInfo");

		private static readonly int _animScalarProp = Shader.PropertyToID("_AnimScalar");

		private static readonly int _animTexturesProp = Shader.PropertyToID("_AnimTextures");

		private static readonly int _crossfadeAnimInfoProp = Shader.PropertyToID("_CrossfadeAnimInfo");

		private static readonly int _crossfadeAnimScalarProp = Shader.PropertyToID("_CrossfadeAnimScalar");

		private static readonly int _crossfadeAnimTimeInfo = Shader.PropertyToID("_CrossfadeAnimTimeInfo");

		private static readonly int _crossfadeData = Shader.PropertyToID("_CrossfadeData");

		private static Dictionary<Mesh, int> _meshCount = new Dictionary<Mesh, int>();

		private static List<Material> _materialCacheLookup = new List<Material>();

		private static HashSet<Material> _setMaterials = new HashSet<Material>();

		private static Dictionary<Mesh, Texture2DArray> _animTextures = new Dictionary<Mesh, Texture2DArray>();

		private int pixelsPerTexture;

		private int textureStartIndex;

		private int textureSizeX;

		private int textureSizeY;

		private MaterialPropertyBlock materialPropertyBlock;

		private Vector4 animInfo;

		private Vector4 animTimeInfo;

		public ShaderMeshAnimation defaultMeshAnimation;

		public ShaderMeshAnimation[] meshAnimations;

		private static Vector4 _shaderTime => Shader.GetGlobalVector(_unityTimeProp);

		public override IMeshAnimation defaultAnimation
		{
			get
			{
				return defaultMeshAnimation;
			}
			set
			{
				defaultMeshAnimation = value as ShaderMeshAnimation;
			}
		}

		public override IMeshAnimation[] animations => meshAnimations;

		protected override void OnEnable()
		{
			base.OnEnable();
			if (Application.isPlaying)
			{
				AddMeshCount(_meshCount);
				SetupTextureData();
				RefreshTimeData();
			}
		}

		protected override void Start()
		{
			base.Start();
			if (Application.isPlaying)
			{
				SetupTextureData();
				RefreshTimeData();
			}
		}

		protected override void OnDisable()
		{
			base.OnDisable();
		}

		protected override void OnDestroy()
		{
			base.OnDestroy();
			RemoveMeshCount(_meshCount);
			if (baseMesh != null && !_meshCount.ContainsKey(baseMesh) && _animTextures.TryGetValue(baseMesh, out Texture2DArray tex))
			{
				if (tex != null)
					Destroy(tex);
				_animTextures.Remove(baseMesh);
			}
		}

		private void OnApplicationFocus(bool focus)
		{
			if (focus && initialized)
				RefreshTimeData();
		}

		protected override bool DisplayFrame(int previousFrame)
		{
			if (materialPropertyBlock == null)
				CreatePropertyBlock();
			if (MeshRenderer != null && materialPropertyBlock != null)
			{
				RefreshTimeData();
				MeshRenderer.SetPropertyBlock(materialPropertyBlock);
			}
			return true;
		}

		protected override void OnCurrentAnimationChanged(IMeshAnimation meshAnimation)
		{
			if (meshAnimation is ShaderMeshAnimation sha)
			{
				textureStartIndex = 0;
				if (meshAnimations != null)
				{
					for (int i = 0; i < meshAnimations.Length; i++)
					{
						if (meshAnimations[i] == sha)
							break;
						if (meshAnimations[i] != null)
							textureStartIndex += meshAnimations[i].textureCount;
					}
				}
				textureSizeX = sha.textureSize.x;
				textureSizeY = sha.textureSize.y;
				pixelsPerTexture = textureSizeX * textureSizeY;
				RefreshTimeData();
			}
		}

		public override void Play(string animationName, float normalizedTime = -1f)
		{
			base.Play(animationName, normalizedTime);
			RefreshTimeData();
		}

		public override void Play(int index)
		{
			base.Play(index);
			RefreshTimeData();
		}

		public override void Play()
		{
			base.Play();
			RefreshTimeData();
		}

		public override void Pause()
		{
			base.Pause();
			RefreshTimeData();
		}

		public override void RestartAnim()
		{
			base.RestartAnim();
			RefreshTimeData();
		}

		public override void Crossfade(int index, float speed)
		{
			Play(index);
		}

		public override void PrepopulateCrossfadePool(int count)
		{
		}

		public override void SetTime(float time, bool instantUpdate = false)
		{
			base.SetTime(time, instantUpdate);
			RefreshTimeData();
		}

		public override void SetTimeNormalized(float time, bool instantUpdate = false)
		{
			base.SetTimeNormalized(time, instantUpdate);
			RefreshTimeData();
		}

		public override void SetAnimations(IMeshAnimation[] meshAnimations)
		{
			if (meshAnimations == null)
			{
				this.meshAnimations = null;
				animationCount = 0;
				return;
			}
			this.meshAnimations = new ShaderMeshAnimation[meshAnimations.Length];
			for (int i = 0; i < meshAnimations.Length; i++)
				this.meshAnimations[i] = meshAnimations[i] as ShaderMeshAnimation;
			animationCount = this.meshAnimations.Length;
			SetupTextureData();
		}

		public override void StoreAdditionalMeshData(Mesh mesh)
		{
		}

		private void RefreshTimeData()
		{
			if (!(currentAnimation is ShaderMeshAnimation sha))
				return;
			if (materialPropertyBlock == null)
				CreatePropertyBlock();
			float now = _shaderTime.y;
			float len = Mathf.Max(0.0001f, sha.length);
			float spd = Mathf.Max(0.0001f, Mathf.Abs(speed * sha.playbackSpeed));
			float duration = len / spd;
			animInfo = new Vector4(textureStartIndex, sha.TotalFrames, textureSizeX, textureSizeY);
			animTimeInfo = new Vector4(now - currentAnimTime, now - currentAnimTime + duration, sha.IsLoopingWrapMode ? 1f : 0f, isPaused ? 1f : 0f);
			if (materialPropertyBlock != null)
			{
				materialPropertyBlock.SetVector(_animInfoProp, animInfo);
				materialPropertyBlock.SetVector(_animScalarProp, sha.animScalar);
				materialPropertyBlock.SetVector(_animTimeProp, animTimeInfo);
				if (MeshRenderer != null)
					MeshRenderer.SetPropertyBlock(materialPropertyBlock);
			}
		}

		private void SetupTextureData()
		{
			if (baseMesh == null || meshAnimations == null || meshAnimations.Length == 0)
				return;
			if (_animTextures.TryGetValue(baseMesh, out Texture2DArray existing) && existing != null)
				return;
			int total = 0;
			int w = 0;
			int h = 0;
			TextureFormat fmt = TextureFormat.RGBAHalf;
			for (int i = 0; i < meshAnimations.Length; i++)
			{
				ShaderMeshAnimation anim = meshAnimations[i];
				if (anim == null || anim.textures == null)
					continue;
				for (int j = 0; j < anim.textures.Length; j++)
				{
					Texture2D tex = anim.textures[j];
					if (tex == null)
						continue;
					if (w == 0)
					{
						w = tex.width;
						h = tex.height;
						fmt = tex.format;
					}
					total++;
				}
			}
			if (total <= 0 || w <= 0 || h <= 0)
				return;
			Texture2DArray array = new Texture2DArray(w, h, total, fmt, false)
			{
				wrapMode = TextureWrapMode.Clamp,
				filterMode = FilterMode.Point
			};
			int slice = 0;
			for (int i = 0; i < meshAnimations.Length; i++)
			{
				ShaderMeshAnimation anim = meshAnimations[i];
				if (anim == null || anim.textures == null)
					continue;
				for (int j = 0; j < anim.textures.Length; j++)
				{
					Texture2D tex = anim.textures[j];
					if (tex == null || tex.width != w || tex.height != h)
						continue;
					if (tex.format == fmt)
						Graphics.CopyTexture(tex, 0, 0, array, slice, 0);
					slice++;
				}
			}
			_animTextures[baseMesh] = array;
			if (MeshRenderer != null)
			{
				MeshRenderer.GetSharedMaterials(_materialCacheLookup);
				for (int i = 0; i < _materialCacheLookup.Count; i++)
				{
					Material mat = _materialCacheLookup[i];
					if (mat != null && _setMaterials.Add(mat))
						mat.SetTexture(_animTexturesProp, array);
				}
			}
		}

		private void CreatePropertyBlock()
		{
			if (materialPropertyBlock == null)
				materialPropertyBlock = new MaterialPropertyBlock();
		}

		private float CalculateShaderNormalizedTime()
		{
			float start = animTimeInfo.x;
			float end = animTimeInfo.y;
			float span = Mathf.Abs(end - start);
			if (span <= 0.0001f)
				return 0f;
			float t = (_shaderTime.y - start) / span;
			return t - Mathf.Floor(t);
		}

		private int CacheKey()
		{
			return baseMesh != null ? baseMesh.GetInstanceID() : GetInstanceID();
		}
	}
}
