namespace wpf_observer.Models
{
    public class RadarSignalTarget
    {
        public int ChannelId { get; set; }

        public string TrackId { get; set; }

        public float ThetaDeg { get; set; }

        public float PhiDeg { get; set; }

        public float DistanceMeters { get; set; }

        public float RadialSpeedMetersPerSecond { get; set; }
    }
}
