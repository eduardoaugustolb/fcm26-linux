using System.Collections.Generic;
using UnityEngine;

namespace SSCVIS
{
	public class ModelDB
	{
		private static GameObject pPlayerSource;
		private static SkinnedMeshRenderer[] pSourceSkinnedMeshes;
		public static int[] bottomsFromClothes = new int[16];

		public static void Clear()
		{
			pPlayerSource = null;
			pSourceSkinnedMeshes = null;
		}

		public static SkinnedMeshRenderer[] GetMeshList()
		{
			if (pSourceSkinnedMeshes != null)
				return pSourceSkinnedMeshes;
			if (pPlayerSource == null)
				pPlayerSource = Resources.Load<GameObject>("3dassets/player/prefab_Male");
			if (pPlayerSource != null)
				pSourceSkinnedMeshes = pPlayerSource.GetComponentsInChildren<SkinnedMeshRenderer>(true);
			return pSourceSkinnedMeshes;
		}

		public static List<string> GetHeadParts(int iID) => new List<string> { "Head" };
		public static List<string> GetHairParts(int iID) => new List<string> { "Hair" };
		public static List<string> GetBeardParts(int iID) => new List<string>();

		public static void RemoveNonMatchingMeshNodes(Transform root, List<string> matches)
		{
			if (root == null || matches == null)
				return;
			SkinnedMeshRenderer[] smrs = root.GetComponentsInChildren<SkinnedMeshRenderer>(true);
			for (int i = 0; i < smrs.Length; i++)
			{
				if (smrs[i] != null && !matches.Contains(smrs[i].name))
					smrs[i].gameObject.SetActive(false);
			}
		}

		public static int BottomsFromClothes(int clothes, int _facialHairID)
		{
			if (bottomsFromClothes != null && clothes >= 0 && clothes < bottomsFromClothes.Length)
				return bottomsFromClothes[clothes];
			return 0;
		}

		public static SkinnedMeshRenderer[] GetClothingSKM(Transform node)
		{
			return node != null ? node.GetComponentsInChildren<SkinnedMeshRenderer>(true) : new SkinnedMeshRenderer[0];
		}

		public static List<string> GetManagerAvatarNodes(Transform root, int body, int clothes, int head, int hair, int facialhair, int eye, int glassesIndex, out SSCVisual3D.ManagerParts managerParts)
		{
			managerParts = new SSCVisual3D.ManagerParts();
			List<string> keep = new List<string>();
			if (root != null)
			{
				managerParts.top = RES3D._FindNodeContains(root, "Top") ?? root;
				managerParts.bottom = RES3D._FindNodeContains(root, "Bottom") ?? root;
			}
			return keep;
		}
	}
}
