using System;
using System.Collections.Generic;

namespace wpf_observer.Services
{
    public sealed class KalmanTrackFilterService
    {
        private readonly Dictionary<string, TrackFilterState> _states = new Dictionary<string, TrackFilterState>(StringComparer.Ordinal);
        private KalmanFilterOptions _options;

        public KalmanTrackFilterService(KalmanFilterOptions options = null)
        {
            _options = (options ?? new KalmanFilterOptions()).Clone();
        }

        public void UpdateOptions(KalmanFilterOptions options)
        {
            if (options == null)
                return;

            _options = options.Clone();
        }

        public FilterResult Apply(string trackId, double measurementX, double measurementY, DateTime timestampUtc)
        {
            if (string.IsNullOrWhiteSpace(trackId))
                return new FilterResult(measurementX, measurementY, 0.0, 0.0);

            if (!_states.TryGetValue(trackId, out TrackFilterState state))
            {
                state = new TrackFilterState(measurementX, measurementY, timestampUtc);
                state.Options = _options;
                _states[trackId] = state;
                return new FilterResult(state.X.Position, state.Y.Position, state.X.Velocity, state.Y.Velocity);
            }

            state.Options = _options;
            PredictState(state, timestampUtc);
            state.X.Update(measurementX, state.Options);
            state.Y.Update(measurementY, state.Options);

            return new FilterResult(state.X.Position, state.Y.Position, state.X.Velocity, state.Y.Velocity);
        }

        public bool TryPredict(string trackId, DateTime timestampUtc, out FilterResult result)
        {
            result = default(FilterResult);

            if (string.IsNullOrWhiteSpace(trackId))
                return false;

            if (!_states.TryGetValue(trackId, out TrackFilterState state))
                return false;

            state.Options = _options;
            PredictState(state, timestampUtc);
            result = new FilterResult(state.X.Position, state.Y.Position, state.X.Velocity, state.Y.Velocity);
            return true;
        }

        public void Remove(string trackId)
        {
            if (string.IsNullOrWhiteSpace(trackId))
                return;

            _states.Remove(trackId);
        }

        public void ResetAll()
        {
            _states.Clear();
        }

        private static void PredictState(TrackFilterState state, DateTime timestampUtc)
        {
            double deltaSeconds = (timestampUtc - state.LastUpdateUtc).TotalSeconds;
            if (deltaSeconds <= 0.0)
                return;

            if (deltaSeconds < 0.03)
                deltaSeconds = 0.03;
            else if (deltaSeconds > 1.0)
                deltaSeconds = 1.0;

            state.X.Predict(deltaSeconds, state.Options);
            state.Y.Predict(deltaSeconds, state.Options);
            state.LastUpdateUtc = timestampUtc;
        }

        public struct FilterResult
        {
            public FilterResult(double x, double y, double velocityX, double velocityY)
            {
                X = x;
                Y = y;
                VelocityX = velocityX;
                VelocityY = velocityY;
            }

            public double X { get; }
            public double Y { get; }
            public double VelocityX { get; }
            public double VelocityY { get; }
        }

        private sealed class TrackFilterState
        {
            public TrackFilterState(double x, double y, DateTime timestampUtc)
            {
                X = new AxisKalmanState(x);
                Y = new AxisKalmanState(y);
                LastUpdateUtc = timestampUtc;
            }

            public AxisKalmanState X { get; }
            public AxisKalmanState Y { get; }
            public DateTime LastUpdateUtc { get; set; }
            public KalmanFilterOptions Options { get; set; }
        }

        private sealed class AxisKalmanState
        {
            private double _p00 = 20.0;
            private double _p01;
            private double _p10;
            private double _p11 = 20.0;

            public AxisKalmanState(double initialPosition)
            {
                Position = initialPosition;
            }

            public double Position { get; private set; }
            public double Velocity { get; private set; }

            public void Predict(double deltaSeconds, KalmanFilterOptions options)
            {
                if (options == null)
                    return;

                Position += Velocity * deltaSeconds;

                double previousP00 = _p00;
                double previousP01 = _p01;
                double previousP10 = _p10;
                double previousP11 = _p11;

                _p00 = previousP00 + deltaSeconds * (previousP10 + previousP01) + (deltaSeconds * deltaSeconds * previousP11) + options.ProcessNoisePosition;
                _p01 = previousP01 + deltaSeconds * previousP11;
                _p10 = previousP10 + deltaSeconds * previousP11;
                _p11 = previousP11 + options.ProcessNoiseVelocity;
            }

            public void Update(double measurement, KalmanFilterOptions options)
            {
                if (options == null)
                    return;

                double innovation = measurement - Position;
                double innovationCovariance = _p00 + options.MeasurementNoise;
                if (innovationCovariance <= 0.0)
                    return;

                double k0 = _p00 / innovationCovariance;
                double k1 = _p10 / innovationCovariance;

                Position += k0 * innovation;
                Velocity += k1 * innovation;

                double previousP00 = _p00;
                double previousP01 = _p01;
                double previousP10 = _p10;
                double previousP11 = _p11;

                _p00 = (1.0 - k0) * previousP00;
                _p01 = (1.0 - k0) * previousP01;
                _p10 = previousP10 - (k1 * previousP00);
                _p11 = previousP11 - (k1 * previousP01);
            }
        }
    }
}
