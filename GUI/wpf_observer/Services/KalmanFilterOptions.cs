namespace wpf_observer.Services
{
    public sealed class KalmanFilterOptions
    {
        public double MeasurementNoise { get; set; } = 8.0;

        public double ProcessNoisePosition { get; set; } = 4.0;

        public double ProcessNoiseVelocity { get; set; } = 20.0;

        public KalmanFilterOptions Clone()
        {
            return new KalmanFilterOptions
            {
                MeasurementNoise = MeasurementNoise,
                ProcessNoisePosition = ProcessNoisePosition,
                ProcessNoiseVelocity = ProcessNoiseVelocity
            };
        }
    }
}
