using System;

public static class Tweener
{
	public enum Type
	{
		None = 0,
		Back_EaseIn = 1,
		Back_EaseOut = 2,
		Back_EaseInOut = 3,
		Bounce_EaseIn = 4,
		Bounce_EaseOut = 5,
		Bounce_EaseInOut = 6,
		Circ_EaseIn = 7,
		Circ_EaseOut = 8,
		Circ_EaseInOut = 9,
		Cubic_EaseIn = 10,
		Cubic_EaseOut = 11,
		Cubic_EaseInOut = 12,
		Elastic_EaseIn = 13,
		Elastic_EaseOut = 14,
		Elastic_EaseInOut = 15,
		Exponential_EaseIn = 16,
		Exponential_EaseOut = 17,
		Exponential_EaseInOut = 18,
		Quadratic_EaseIn = 19,
		Quadratic_EaseOut = 20,
		Quadratic_EaseInOut = 21,
		Quartic_EaseIn = 22,
		Quartic_EaseOut = 23,
		Quartic_EaseInOut = 24,
		Quintic_EaseIn = 25,
		Quintic_EaseOut = 26,
		Quintic_EaseInOut = 27,
		Sinusoidal_EaseIn = 28,
		Sinusoidal_EaseOut = 29,
		Sinusoidal_EaseInOut = 30,
		Strong_EaseIn = 31,
		Strong_EaseOut = 32,
		Strong_EaseInOut = 33
	}

	public static class Back
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float overshoot, float unusedPeriod)
		{
			time /= duration;
			return changeValue * time * time * ((overshoot + 1f) * time - overshoot) + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float overshoot, float unusedPeriod)
		{
			time = time / duration - 1f;
			return changeValue * (time * time * ((overshoot + 1f) * time + overshoot) + 1f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float overshoot, float unusedPeriod)
		{
			overshoot *= 1.525f;
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * (time * time * ((overshoot + 1f) * time - overshoot)) + startValue;
			time -= 2f;
			return changeValue / 2f * (time * time * ((overshoot + 1f) * time + overshoot) + 2f) + startValue;
		}
	}

	public static class Bounce
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return changeValue - EaseOut(duration - time, 0f, changeValue, duration, 0f, 0f) + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			if (time < 1f / 2.75f)
				return changeValue * (7.5625f * time * time) + startValue;
			if (time < 2f / 2.75f)
			{
				time -= 1.5f / 2.75f;
				return changeValue * (7.5625f * time * time + 0.75f) + startValue;
			}
			if (time < 2.5f / 2.75f)
			{
				time -= 2.25f / 2.75f;
				return changeValue * (7.5625f * time * time + 0.9375f) + startValue;
			}
			time -= 2.625f / 2.75f;
			return changeValue * (7.5625f * time * time + 0.984375f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			if (time < duration / 2f)
				return EaseIn(time * 2f, 0f, changeValue, duration, 0f, 0f) * 0.5f + startValue;
			return EaseOut(time * 2f - duration, 0f, changeValue, duration, 0f, 0f) * 0.5f + changeValue * 0.5f + startValue;
		}
	}

	public static class Circ
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return -changeValue * ((float)Math.Sqrt(1f - time * time) - 1f) + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time = time / duration - 1f;
			return changeValue * (float)Math.Sqrt(1f - time * time) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration / 2f;
			if (time < 1f)
				return -changeValue / 2f * ((float)Math.Sqrt(1f - time * time) - 1f) + startValue;
			time -= 2f;
			return changeValue / 2f * ((float)Math.Sqrt(1f - time * time) + 1f) + startValue;
		}
	}

	public static class Cubic
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return changeValue * time * time * time + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time = time / duration - 1f;
			return changeValue * (time * time * time + 1f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * time * time * time + startValue;
			time -= 2f;
			return changeValue / 2f * (time * time * time + 2f) + startValue;
		}
	}

	public static class Elastic
	{
		private const float TwoPi = (float)Math.PI * 2f;

		public static float EaseIn(float time, float startValue, float changeValue, float duration)
		{
			return EaseIn(time, startValue, changeValue, duration, 0f, 0f);
		}

		public static float EaseIn(float time, float startValue, float changeValue, float duration, float amplitude, float period)
		{
			if (time == 0f)
				return startValue;
			time /= duration;
			if (time == 1f)
				return startValue + changeValue;
			if (period == 0f)
				period = duration * 0.3f;
			float s;
			if (amplitude == 0f || Math.Abs(amplitude) < Math.Abs(changeValue))
			{
				amplitude = changeValue;
				s = period / 4f;
			}
			else
				s = period / TwoPi * (float)Math.Asin(changeValue / amplitude);
			time -= 1f;
			return -(amplitude * (float)Math.Pow(2.0, 10.0 * time) * (float)Math.Sin((time * duration - s) * TwoPi / period)) + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration)
		{
			return EaseOut(time, startValue, changeValue, duration, 0f, 0f);
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float amplitude, float period)
		{
			if (time == 0f)
				return startValue;
			time /= duration;
			if (time == 1f)
				return startValue + changeValue;
			if (period == 0f)
				period = duration * 0.3f;
			float s;
			if (amplitude == 0f || Math.Abs(amplitude) < Math.Abs(changeValue))
			{
				amplitude = changeValue;
				s = period / 4f;
			}
			else
				s = period / TwoPi * (float)Math.Asin(changeValue / amplitude);
			return amplitude * (float)Math.Pow(2.0, -10.0 * time) * (float)Math.Sin((time * duration - s) * TwoPi / period) + changeValue + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration)
		{
			return EaseInOut(time, startValue, changeValue, duration, 0f, 0f);
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float amplitude, float period)
		{
			if (time == 0f)
				return startValue;
			time /= duration / 2f;
			if (time == 2f)
				return startValue + changeValue;
			if (period == 0f)
				period = duration * 0.45f;
			float s;
			if (amplitude == 0f || Math.Abs(amplitude) < Math.Abs(changeValue))
			{
				amplitude = changeValue;
				s = period / 4f;
			}
			else
				s = period / TwoPi * (float)Math.Asin(changeValue / amplitude);
			if (time < 1f)
			{
				time -= 1f;
				return -(amplitude * (float)Math.Pow(2.0, 10.0 * time) * (float)Math.Sin((time * duration - s) * TwoPi / period)) + startValue;
			}
			time -= 1f;
			return amplitude * (float)Math.Pow(2.0, -10.0 * time) * (float)Math.Sin((time * duration - s) * TwoPi / period) + changeValue + startValue;
		}
	}

	public static class Expo
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return time == 0f ? startValue : changeValue * (float)Math.Pow(2.0, 10.0 * (time / duration - 1.0)) + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return time == duration ? startValue + changeValue : changeValue * (-(float)Math.Pow(2.0, -10.0 * time / duration) + 1f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			if (time == 0f)
				return startValue;
			if (time == duration)
				return startValue + changeValue;
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * (float)Math.Pow(2.0, 10.0 * (time - 1.0)) + startValue;
			time -= 1f;
			return changeValue / 2f * (-(float)Math.Pow(2.0, -10.0 * time) + 2f) + startValue;
		}
	}

	public static class Linear
	{
		public static float EaseNone(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return changeValue * time / duration + startValue;
		}
	}

	public static class Quad
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return changeValue * time * time + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return -changeValue * time * (time - 2f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * time * time + startValue;
			time -= 1f;
			return -changeValue / 2f * (time * (time - 2f) - 1f) + startValue;
		}
	}

	public static class Quart
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return changeValue * time * time * time * time + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time = time / duration - 1f;
			return -changeValue * (time * time * time * time - 1f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * time * time * time * time + startValue;
			time -= 2f;
			return -changeValue / 2f * (time * time * time * time - 2f) + startValue;
		}
	}

	public static class Quint
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration;
			return changeValue * time * time * time * time * time + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time = time / duration - 1f;
			return changeValue * (time * time * time * time * time + 1f) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			time /= duration / 2f;
			if (time < 1f)
				return changeValue / 2f * time * time * time * time * time + startValue;
			time -= 2f;
			return changeValue / 2f * (time * time * time * time * time + 2f) + startValue;
		}
	}

	public static class Sine
	{
		private const float PiOver2 = (float)Math.PI / 2f;

		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return -changeValue * (float)Math.Cos(time / duration * PiOver2) + changeValue + startValue;
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return changeValue * (float)Math.Sin(time / duration * PiOver2) + startValue;
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return -changeValue / 2f * ((float)Math.Cos((float)Math.PI * time / duration) - 1f) + startValue;
		}
	}

	public static class Strong
	{
		public static float EaseIn(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return Quint.EaseIn(time, startValue, changeValue, duration, 0f, 0f);
		}

		public static float EaseOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return Quint.EaseOut(time, startValue, changeValue, duration, 0f, 0f);
		}

		public static float EaseInOut(float time, float startValue, float changeValue, float duration, float unusedOvershootOrAmplitude, float unusedPeriod)
		{
			return Quint.EaseInOut(time, startValue, changeValue, duration, 0f, 0f);
		}
	}

	public static float Tween(Type tweenType, float time, float startValue, float changeValue, float duration, float overshoot, float period)
	{
		switch (tweenType)
		{
			case Type.None: return Linear.EaseNone(time, startValue, changeValue, duration, overshoot, period);
			case Type.Back_EaseIn: return Back.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Back_EaseOut: return Back.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Back_EaseInOut: return Back.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Bounce_EaseIn: return Bounce.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Bounce_EaseOut: return Bounce.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Bounce_EaseInOut: return Bounce.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Circ_EaseIn: return Circ.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Circ_EaseOut: return Circ.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Circ_EaseInOut: return Circ.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Cubic_EaseIn: return Cubic.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Cubic_EaseOut: return Cubic.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Cubic_EaseInOut: return Cubic.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Elastic_EaseIn: return Elastic.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Elastic_EaseOut: return Elastic.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Elastic_EaseInOut: return Elastic.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Exponential_EaseIn: return Expo.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Exponential_EaseOut: return Expo.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Exponential_EaseInOut: return Expo.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quadratic_EaseIn: return Quad.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quadratic_EaseOut: return Quad.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quadratic_EaseInOut: return Quad.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quartic_EaseIn: return Quart.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quartic_EaseOut: return Quart.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quartic_EaseInOut: return Quart.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quintic_EaseIn: return Quint.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quintic_EaseOut: return Quint.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Quintic_EaseInOut: return Quint.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Sinusoidal_EaseIn: return Sine.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Sinusoidal_EaseOut: return Sine.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Sinusoidal_EaseInOut: return Sine.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Strong_EaseIn: return Strong.EaseIn(time, startValue, changeValue, duration, overshoot, period);
			case Type.Strong_EaseOut: return Strong.EaseOut(time, startValue, changeValue, duration, overshoot, period);
			case Type.Strong_EaseInOut: return Strong.EaseInOut(time, startValue, changeValue, duration, overshoot, period);
			default: return Linear.EaseNone(time, startValue, changeValue, duration, overshoot, period);
		}
	}
}
