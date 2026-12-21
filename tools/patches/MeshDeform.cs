using UnityEngine;

public class MeshDeform : MonoBehaviour
{
	public MeshFilter meshFilter;
	public Transform forceLoc;
	public bool applyforce;

	private Vector3[] originalvert;
	private Vector3[] velocities;
	private float fTimer;

	private void Start()
	{
		if (meshFilter == null)
			meshFilter = GetComponent<MeshFilter>();
		if (meshFilter != null && meshFilter.mesh != null)
		{
			originalvert = meshFilter.mesh.vertices;
			velocities = new Vector3[originalvert.Length];
		}
	}

	public void ApplyForce(Vector3 wordPos, Vector3 worldDir)
	{
		if (meshFilter == null)
			meshFilter = GetComponent<MeshFilter>();
		if (meshFilter == null || meshFilter.mesh == null)
			return;
		if (originalvert == null || originalvert.Length == 0)
		{
			originalvert = meshFilter.mesh.vertices;
			velocities = new Vector3[originalvert.Length];
		}
		Vector3 localPos = transform.InverseTransformPoint(wordPos);
		Vector3 localDir = transform.InverseTransformDirection(worldDir);
		for (int i = 0; i < originalvert.Length; i++)
		{
			float dist = Vector3.Distance(originalvert[i], localPos);
			float falloff = Mathf.Clamp01(1f - dist / 4f);
			if (falloff > 0f)
				velocities[i] += localDir * (falloff * 0.25f);
		}
		fTimer = 1.5f;
	}

	private void Update()
	{
		if (applyforce && forceLoc != null)
		{
			applyforce = false;
			ApplyForce(forceLoc.position, Vector3.forward);
		}
		if (fTimer <= 0f || originalvert == null || meshFilter == null || meshFilter.mesh == null)
			return;
		fTimer -= Time.deltaTime;
		Mesh mesh = meshFilter.mesh;
		Vector3[] verts = mesh.vertices;
		float dt = Mathf.Min(Time.deltaTime, 0.05f);
		for (int i = 0; i < verts.Length && i < originalvert.Length; i++)
		{
			Vector3 displacement = verts[i] - originalvert[i];
			velocities[i] -= displacement * (18f * dt);
			velocities[i] *= Mathf.Clamp01(1f - 6f * dt);
			verts[i] += velocities[i] * dt;
		}
		mesh.vertices = verts;
		mesh.RecalculateBounds();
	}
}
