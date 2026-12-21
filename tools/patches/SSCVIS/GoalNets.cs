using UnityEngine;

namespace SSCVIS
{
	public class GoalNets
	{
		private float fAmplitude;
		private int iGoalAnim;
		private float t;
		private MeshDeform[] goalNets = new MeshDeform[2];

		public void SetGoalMesh(MeshDeform meshD, int index)
		{
			if (goalNets == null)
				goalNets = new MeshDeform[2];
			if (index >= 0 && index < goalNets.Length)
				goalNets[index] = meshD;
		}

		public void SetGoal(float max, int index, Vector3 ballPos, Vector3 ballVel)
		{
			fAmplitude = max;
			iGoalAnim = index + 1;
			t = 0f;
			if (goalNets != null && index >= 0 && index < goalNets.Length && goalNets[index] != null)
				goalNets[index].ApplyForce(ballPos, ballVel * Mathf.Max(0.25f, max));
		}

		public void Pitch_RenderGoals()
		{
			if (iGoalAnim <= 0)
				return;
			t += Time.deltaTime;
			if (t > 2f)
			{
				iGoalAnim = 0;
				fAmplitude = 0f;
			}
		}
	}
}
