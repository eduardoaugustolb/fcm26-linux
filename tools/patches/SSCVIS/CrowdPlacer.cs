using UnityEngine;

namespace SSCVIS
{
	public class CrowdPlacer : MonoBehaviour
	{
		private const float xSpacing = 0.643687f;
		private const float ySpacing = 0.988f;

		public void CreateCrowd()
		{
			if (SSCVisual3D.currentInstance != null)
				SSCVisual3D.currentInstance.RegisterCrowdNode(gameObject);
		}
	}
}
