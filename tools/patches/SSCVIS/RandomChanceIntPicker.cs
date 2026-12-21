using UnityEngine;

namespace SSCVIS
{
	public class RandomChanceIntPicker
	{
		private int[] results = new int[32];
		private int[] chances = new int[32];
		private int totalChance;
		private int entries;

		public void AddChance(int r, int chance)
		{
			if (chance <= 0 || entries >= results.Length)
				return;
			results[entries] = r;
			chances[entries] = chance;
			totalChance += chance;
			entries++;
		}

		public int Pick()
		{
			if (entries == 0 || totalChance <= 0)
				return 0;
			int roll = Random.Range(0, totalChance);
			int acc = 0;
			for (int i = 0; i < entries; i++)
			{
				acc += chances[i];
				if (roll < acc)
					return results[i];
			}
			return results[entries - 1];
		}
	}
}
