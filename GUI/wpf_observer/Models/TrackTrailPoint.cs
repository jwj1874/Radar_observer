namespace wpf_observer.Models
{
    public class TrackTrailPoint
    {
        public double X { get; set; }

        public double Y { get; set; }

        public double Left => X - 3.0;

        public double Top => Y - 3.0;

        public bool IsFriendly { get; set; }

        public uint DwellId { get; set; }
    }
}
