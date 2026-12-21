using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using UnityEngine;

namespace FSG.MeshAnimator
{
	public class MeshAnimatorManager : MonoBehaviour
	{
		[CompilerGenerated]
		private sealed class _003CUnscaledUpdate_003Ed__13 : IEnumerator<object>, IEnumerator, IDisposable
		{
			private int _003C_003E1__state;

			private object _003C_003E2__current;

			public MeshAnimatorManager _003C_003E4__this;

			object IEnumerator<object>.Current
			{
				[DebuggerHidden]
				get
				{
					return _003C_003E2__current;
				}
			}

			object IEnumerator.Current
			{
				[DebuggerHidden]
				get
				{
					return _003C_003E2__current;
				}
			}

			[DebuggerHidden]
			public _003CUnscaledUpdate_003Ed__13(int _003C_003E1__state)
			{
				this._003C_003E1__state = _003C_003E1__state;
			}

			[DebuggerHidden]
			void IDisposable.Dispose()
			{
			}

			private bool MoveNext()
			{
				if (_003C_003E1__state == 0)
				{
					_003C_003E1__state = -1;
				}
				if (_mode != AnimatorUpdateMode.UnscaledTime)
				{
					return false;
				}
				_003C_003E4__this.UpdateTick(Time.unscaledTime);
				_003C_003E2__current = null;
				_003C_003E1__state = 1;
				return true;
			}

			bool IEnumerator.MoveNext()
			{
				return this.MoveNext();
			}

			[DebuggerHidden]
			void IEnumerator.Reset()
			{
				throw new NotSupportedException();
			}
		}

		private static AnimatorUpdateMode _mode;

		private static MeshAnimatorManager _instance;

		private static List<IMeshAnimator> _animators = new List<IMeshAnimator>();

		private static List<IMeshAnimator> _addAnimators = new List<IMeshAnimator>();

		private static List<IMeshAnimator> _removeAnimators = new List<IMeshAnimator>();

		public static int AnimatorCount => _animators.Count;

		public static MeshAnimatorManager Instance
		{
			get
			{
				if (_instance == null)
				{
					GameObject go = new GameObject("MeshAnimatorManager");
					DontDestroyOnLoad(go);
					_instance = go.AddComponent<MeshAnimatorManager>();
				}
				return _instance;
			}
		}

		public static void AddAnimator(IMeshAnimator animator)
		{
			if (animator == null)
				return;
			_removeAnimators.Remove(animator);
			if (!_addAnimators.Contains(animator) && !_animators.Contains(animator))
				_addAnimators.Add(animator);
			if (_instance == null && Application.isPlaying)
			{
				_ = Instance;
			}
		}

		public static void RemoveAnimator(IMeshAnimator animator)
		{
			if (animator == null)
				return;
			_addAnimators.Remove(animator);
			if (_animators.Contains(animator) && !_removeAnimators.Contains(animator))
				_removeAnimators.Add(animator);
		}

		public static void SetUpdateMode(AnimatorUpdateMode updateMode)
		{
			_mode = updateMode;
			if (_instance != null && updateMode == AnimatorUpdateMode.UnscaledTime)
			{
				_instance.StartCoroutine(_instance.UnscaledUpdate());
			}
		}

		private void Awake()
		{
			if (_instance != null && _instance != this)
			{
				Destroy(gameObject);
				return;
			}
			_instance = this;
			if (_mode == AnimatorUpdateMode.UnscaledTime)
				StartCoroutine(UnscaledUpdate());
		}

		[IteratorStateMachine(typeof(_003CUnscaledUpdate_003Ed__13))]
		private IEnumerator UnscaledUpdate()
		{
			return new _003CUnscaledUpdate_003Ed__13(0) { _003C_003E4__this = this };
		}

		private void Update()
		{
			if (_mode == AnimatorUpdateMode.Normal)
				UpdateTick(Time.time);
		}

		private void FixedUpdate()
		{
			if (_mode == AnimatorUpdateMode.Fixed)
				UpdateTick(Time.fixedTime);
		}

		private void UpdateTick(float time)
		{
			if (_removeAnimators.Count > 0)
			{
				for (int i = 0; i < _removeAnimators.Count; i++)
					_animators.Remove(_removeAnimators[i]);
				_removeAnimators.Clear();
			}
			if (_addAnimators.Count > 0)
			{
				for (int i = 0; i < _addAnimators.Count; i++)
					_animators.Add(_addAnimators[i]);
				_addAnimators.Clear();
			}
			for (int i = 0; i < _animators.Count; i++)
			{
				IMeshAnimator anim = _animators[i];
				if (anim != null && anim.NextTick <= time)
					anim.UpdateTick(time);
			}
		}
	}
}
