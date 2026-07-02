using System;
using System.Collections.Generic;
using System.Linq;
using wpf_observer.Models;

namespace wpf_observer.Services
{
    public class TrackIdentityService
    {
        private readonly object _syncRoot = new object();
        private readonly Dictionary<int, Dictionary<string, TrackState>> _trackStatesByChannel = new Dictionary<int, Dictionary<string, TrackState>>();
        private int _nextTrackNumber = 1;
        private uint? _lastProcessedDwellId;

        private const double MatchDistanceThresholdMeters = 350.0;
        private const double MatchAngleThresholdDegrees = 10.0;
        private const int MaxMissedChannelVisits = 3;

        public void AssignIdentities(RadarSignalFrame frame)
        {
            if (frame == null)
                return;

            lock (_syncRoot)
            {
                ResetIfDwellSequenceRestarted(frame.DwellId);

                List<RadarSignalTarget> targets = frame.Targets ?? new List<RadarSignalTarget>();
                var targetsByChannel = targets
                    .Where(target => target != null && target.ChannelId > 0)
                    .GroupBy(target => target.ChannelId);

                foreach (IGrouping<int, RadarSignalTarget> channelGroup in targetsByChannel)
                {
                    Dictionary<string, TrackState> channelTrackStates = GetOrCreateChannelTrackStates(channelGroup.Key);
                    MarkChannelTracksUnmatched(channelTrackStates);

                    foreach (RadarSignalTarget target in channelGroup)
                    {
                        TrackState matchedTrack = FindBestMatch(channelTrackStates, target);
                        if (matchedTrack == null)
                        {
                            matchedTrack = CreateTrackState(channelGroup.Key, target);
                            channelTrackStates[matchedTrack.TrackId] = matchedTrack;
                        }
                        else
                        {
                            UpdateTrackState(matchedTrack, target);
                        }

                        matchedTrack.LastMatchedDwellId = frame.DwellId;
                        matchedTrack.MissedChannelVisitCount = 0;
                        matchedTrack.MatchedInCurrentFrame = true;
                        target.TrackId = matchedTrack.TrackId;
                    }

                    foreach (TrackState state in channelTrackStates.Values)
                    {
                        if (!state.MatchedInCurrentFrame)
                            state.MissedChannelVisitCount++;
                    }

                    RemoveExpiredTracks(channelGroup.Key, channelTrackStates);
                }

                _lastProcessedDwellId = frame.DwellId;
            }
        }

        private void ResetIfDwellSequenceRestarted(uint dwellId)
        {
            if (_lastProcessedDwellId.HasValue && dwellId < _lastProcessedDwellId.Value)
            {
                _trackStatesByChannel.Clear();
                _nextTrackNumber = 1;
            }
        }

        private Dictionary<string, TrackState> GetOrCreateChannelTrackStates(int channelId)
        {
            if (!_trackStatesByChannel.TryGetValue(channelId, out Dictionary<string, TrackState> channelTrackStates))
            {
                channelTrackStates = new Dictionary<string, TrackState>(StringComparer.Ordinal);
                _trackStatesByChannel[channelId] = channelTrackStates;
            }

            return channelTrackStates;
        }

        private static void MarkChannelTracksUnmatched(Dictionary<string, TrackState> channelTrackStates)
        {
            foreach (TrackState state in channelTrackStates.Values)
                state.MatchedInCurrentFrame = false;
        }

        private TrackState FindBestMatch(Dictionary<string, TrackState> channelTrackStates, RadarSignalTarget target)
        {
            double bestScore = double.MaxValue;
            TrackState bestMatch = null;

            foreach (TrackState state in channelTrackStates.Values)
            {
                if (state.MatchedInCurrentFrame || state.MissedChannelVisitCount > MaxMissedChannelVisits)
                    continue;

                double distanceDifferenceMeters = GetCartesianDistanceMeters(state, target);
                double angleDifferenceDegrees = GetAngularDifferenceDegrees(state.PhiDeg, target.PhiDeg);

                if (distanceDifferenceMeters > MatchDistanceThresholdMeters || angleDifferenceDegrees > MatchAngleThresholdDegrees)
                    continue;

                double score = distanceDifferenceMeters + (angleDifferenceDegrees * 10.0);
                if (score < bestScore)
                {
                    bestScore = score;
                    bestMatch = state;
                }
            }

            return bestMatch;
        }

        private TrackState CreateTrackState(int channelId, RadarSignalTarget target)
        {
            return new TrackState
            {
                ChannelId = channelId,
                TrackId = $"TGT-{_nextTrackNumber++:00}",
                DistanceMeters = target.DistanceMeters,
                PhiDeg = target.PhiDeg
            };
        }

        private static void UpdateTrackState(TrackState state, RadarSignalTarget target)
        {
            state.DistanceMeters = target.DistanceMeters;
            state.PhiDeg = target.PhiDeg;
        }

        private void RemoveExpiredTracks(int channelId, Dictionary<string, TrackState> channelTrackStates)
        {
            string[] expiredTrackIds = channelTrackStates.Values
                .Where(state => state.MissedChannelVisitCount > MaxMissedChannelVisits)
                .Select(state => state.TrackId)
                .ToArray();

            foreach (string trackId in expiredTrackIds)
                channelTrackStates.Remove(trackId);

            if (channelTrackStates.Count == 0)
                _trackStatesByChannel.Remove(channelId);
        }

        private static double GetCartesianDistanceMeters(TrackState state, RadarSignalTarget target)
        {
            ToCartesian(state.DistanceMeters, state.PhiDeg, out double stateX, out double stateY);
            ToCartesian(target.DistanceMeters, target.PhiDeg, out double targetX, out double targetY);

            double deltaX = stateX - targetX;
            double deltaY = stateY - targetY;
            return Math.Sqrt((deltaX * deltaX) + (deltaY * deltaY));
        }

        private static void ToCartesian(double distanceMeters, double phiDeg, out double x, out double y)
        {
            double phiRad = phiDeg * Math.PI / 180.0;
            x = Math.Sin(phiRad) * distanceMeters;
            y = Math.Cos(phiRad) * distanceMeters;
        }

        private static double GetAngularDifferenceDegrees(double firstDeg, double secondDeg)
        {
            double delta = Math.Abs(firstDeg - secondDeg) % 360.0;
            return delta > 180.0 ? 360.0 - delta : delta;
        }

        private sealed class TrackState
        {
            public int ChannelId { get; set; }
            public string TrackId { get; set; }
            public double DistanceMeters { get; set; }
            public double PhiDeg { get; set; }
            public uint LastMatchedDwellId { get; set; }
            public int MissedChannelVisitCount { get; set; }
            public bool MatchedInCurrentFrame { get; set; }
        }
    }
}
