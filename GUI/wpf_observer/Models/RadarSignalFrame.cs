using System;
using System.Collections.Generic;

namespace wpf_observer.Models
{
    public class RadarSignalFrame
    {
        public uint DwellId { get; set; }

        public uint TargetNum { get; set; }

        public float ThetaDeg { get; set; }

        public float PhiDeg { get; set; }

        public double PcTime { get; set; }

        public double MtiTime { get; set; }

        public double MtdTime { get; set; }

        public double CfarTime { get; set; }

        public double ClusterTime { get; set; }

        public double TotalProcessingTimeSeconds => PcTime + MtiTime + MtdTime + CfarTime + ClusterTime;

        public DateTime ReceivedAtUtc { get; set; }

        public List<RadarSignalTarget> Targets { get; set; } = new List<RadarSignalTarget>();
    }
}
