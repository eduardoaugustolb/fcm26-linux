using System.Collections;
using System.Collections.Generic;
using UnityEngine;

namespace SSCVIS
{
	public class RES3D
	{
		public static void _BuilArrayRecursive(List<Transform> ta, Transform root, ref int curDepth, int maxDepth = 10, List<string> ignoreNodes = null)
		{
			if (ta == null || root == null || curDepth > maxDepth)
				return;
			if (ignoreNodes != null && ignoreNodes.Contains(root.name))
				return;
			ta.Add(root);
			curDepth++;
			for (int i = 0; i < root.childCount; i++)
				_BuilArrayRecursive(ta, root.GetChild(i), ref curDepth, maxDepth, ignoreNodes);
			curDepth--;
		}

		public static List<Transform> _BuildList(Transform root, int maxDepth = 12, List<string> ignoreNodes = null)
		{
			List<Transform> list = new List<Transform>();
			int depth = 0;
			_BuilArrayRecursive(list, root, ref depth, maxDepth, ignoreNodes);
			return list;
		}

		public static Transform _FindNode(Transform root, string sName)
		{
			if (root == null || string.IsNullOrEmpty(sName))
				return null;
			if (root.name == sName)
				return root;
			for (int i = 0; i < root.childCount; i++)
			{
				Transform found = _FindNode(root.GetChild(i), sName);
				if (found != null)
					return found;
			}
			return null;
		}

		public static Transform _FindNodeContains(Transform root, string sName)
		{
			if (root == null || string.IsNullOrEmpty(sName))
				return null;
			if (root.name.IndexOf(sName, System.StringComparison.OrdinalIgnoreCase) >= 0)
				return root;
			for (int i = 0; i < root.childCount; i++)
			{
				Transform found = _FindNodeContains(root.GetChild(i), sName);
				if (found != null)
					return found;
			}
			return null;
		}

		public static void _HashMapAddRecursive(Hashtable map, Transform root)
		{
			if (map == null || root == null)
				return;
			if (!map.ContainsKey(root.name))
				map.Add(root.name, root);
			for (int i = 0; i < root.childCount; i++)
				_HashMapAddRecursive(map, root.GetChild(i));
		}

		public static Hashtable _BuildHashMap(Transform root)
		{
			Hashtable map = new Hashtable();
			_HashMapAddRecursive(map, root);
			return map;
		}

		public static SkinnedMeshRenderer GetSourceSKinnedMesh(string name)
		{
			SkinnedMeshRenderer[] list = ModelDB.GetMeshList();
			return _FindMeshNamed(name, list);
		}

		public static SkinnedMeshRenderer _FindMeshNamed(string name, SkinnedMeshRenderer[] sms)
		{
			if (sms == null || string.IsNullOrEmpty(name))
				return null;
			for (int i = 0; i < sms.Length; i++)
			{
				if (sms[i] != null && sms[i].name == name)
					return sms[i];
			}
			return null;
		}

		public static void R3D_PlayersUpdate()
		{
		}
	}
}
