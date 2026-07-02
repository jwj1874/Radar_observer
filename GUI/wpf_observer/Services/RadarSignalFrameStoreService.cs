using System.Collections.Generic;
using wpf_observer.Models;

namespace wpf_observer.Services
{
    public class RadarSignalFrameStoreService
    {
        private readonly object _syncRoot = new object();
        private readonly Dictionary<uint, RadarSignalFrame> _framesByDwellId = new Dictionary<uint, RadarSignalFrame>();

        public void SaveFrame(RadarSignalFrame frame)
        {
            if (frame == null)
                return;

            RadarSignalFrame snapshot = CloneFrame(frame);

            lock (_syncRoot)
            {
                _framesByDwellId[snapshot.DwellId] = snapshot;
            }
        }

        public bool TryGetFrame(uint dwellId, out RadarSignalFrame frame)
        {
            lock (_syncRoot)
            {
                if (_framesByDwellId.TryGetValue(dwellId, out RadarSignalFrame storedFrame))
                {
                    frame = CloneFrame(storedFrame);
                    return true;
                }
            }

            frame = null;
            return false;
        }

        public IReadOnlyList<RadarSignalFrame> GetAllFrames()
        {
            lock (_syncRoot)
            {
                var frames = new List<RadarSignalFrame>(_framesByDwellId.Count);
                foreach (RadarSignalFrame frame in _framesByDwellId.Values)
                {
                    frames.Add(CloneFrame(frame));
                }

                return frames;
            }
        }

        private static RadarSignalFrame CloneFrame(RadarSignalFrame source)
        {
            var clone = new RadarSignalFrame
            {
                DwellId = source.DwellId,
                TargetNum = source.TargetNum,
                ThetaDeg = source.ThetaDeg,
                PhiDeg = source.PhiDeg,
                PcTime = source.PcTime,
                MtiTime = source.MtiTime,
                MtdTime = source.MtdTime,
                CfarTime = source.CfarTime,
                ClusterTime = source.ClusterTime,
                ReceivedAtUtc = source.ReceivedAtUtc
            };

            foreach (RadarSignalTarget target in source.Targets)
            {
                clone.Targets.Add(new RadarSignalTarget
                {
                    ChannelId = target.ChannelId,
                    TrackId = target.TrackId,
                    ThetaDeg = target.ThetaDeg,
                    PhiDeg = target.PhiDeg,
                    DistanceMeters = target.DistanceMeters,
                    RadialSpeedMetersPerSecond = target.RadialSpeedMetersPerSecond
                });
            }

            return clone;
        }
    }
}
