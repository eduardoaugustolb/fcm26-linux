using System.IO;

namespace SSCEngine
{
	public class BallLookUpTable
	{
		public float fBaseSpeed;
		public float[] fDistances;

		public void Write(string filename)
		{
			if (fDistances == null || string.IsNullOrEmpty(filename))
				return;
			using (BinaryWriter bw = new BinaryWriter(File.Open(filename, FileMode.Create)))
			{
				bw.Write(fBaseSpeed);
				bw.Write(fDistances.Length);
				for (int i = 0; i < fDistances.Length; i++)
					bw.Write(fDistances[i]);
			}
		}

		public bool Read(string filename)
		{
			if (string.IsNullOrEmpty(filename) || !File.Exists(filename))
				return false;
			using (BinaryReader br = new BinaryReader(File.Open(filename, FileMode.Open, FileAccess.Read)))
			{
				fBaseSpeed = br.ReadSingle();
				int count = br.ReadInt32();
				fDistances = new float[count];
				for (int i = 0; i < count; i++)
					fDistances[i] = br.ReadSingle();
			}
			return true;
		}

		public int SearchBinary(float fVal)
		{
			int lo = 0;
			int hi = fDistances.Length - 1;
			if (hi < 1)
				return 0;
			while (lo < hi)
			{
				int mid = (lo + hi) >> 1;
				float cur = fDistances[mid];
				if (cur > fVal)
					hi = mid - 1;
				else if (cur < fVal)
					lo = mid + 1;
				else
					return mid;
			}
			return lo;
		}

		public float SearchBinaryInterpolate(float fVal)
		{
			if (fDistances == null || fDistances.Length < 2)
				return 0f;
			int lo = 0;
			int hi = fDistances.Length - 1;
			while (lo <= hi)
			{
				int mid = (lo + hi) >> 1;
				float cur = fDistances[mid];
				if (cur > fVal)
				{
					hi = mid - 1;
					if (lo >= mid) break;
				}
				else if (cur < fVal)
				{
					lo = mid + 1;
					if (mid >= hi) break;
				}
				else
				{
					lo = mid;
					break;
				}
			}
			if (lo >= fDistances.Length - 1)
				lo = fDistances.Length - 1;
			if (lo <= 0)
				lo = 1;
			float highVal = fDistances[lo];
			float lowVal = fDistances[lo - 1];
			float denom = highVal - lowVal;
			if (denom == 0f)
				return (float)lo;
			return (fVal - lowVal) / denom + (float)lo;
		}
	}
}
