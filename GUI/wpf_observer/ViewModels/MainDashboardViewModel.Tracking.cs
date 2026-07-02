using System;
using System.Collections.Generic;
using wpf_observer.Models;
using wpf_observer.Services;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        private const int MaxTrackTrailPointCount = 48;
        private const double MinTrackTrailPointDistancePixels = 0.25;

        public AircraftTrack SelectedTrack
        {
            get => _selectedTrack;
            set
            {
                if (_selectedTrack == value)
                    return;

                _selectedTrack = value;
                OnPropertyChanged();
                OnPropertyChanged(nameof(SelectedTrackNameDisplay));
            }
        }

        public string SelectedTrackNameDisplay => SelectedTrack?.Id ?? NoSelectedTrackText;

        private void ApplySignalFrame(RadarSignalFrame frame)
        {
            if (frame == null)
                return;

            if (frame.ReceivedAtUtc == default(DateTime))
                frame.ReceivedAtUtc = DateTime.UtcNow;

            _latestSignalFrame = frame;
            AppendProcessingTimelineFrame(frame);
            UpdateDisplayAngles(frame);
            RaiseSignalDisplayChanged();

            bool hasNewTrack = false;
            int currentChannelId = GetTrackChannelId(frame);

            foreach (RadarSignalTarget target in frame.Targets)
            {
                if (target == null || string.IsNullOrWhiteSpace(target.TrackId))
                    continue;

                int targetSector = GetSweepSectorIndex(target.PhiDeg);
                AircraftTrack track = FindTrack(target.TrackId);
                if (track == null)
                {
                    track = CreateTrack(target.TrackId);
                    AddTrack(track);
                    hasNewTrack = true;
                }

                UpdateTrack(track, target, targetSector, frame.DwellId, target.ChannelId);
            }

            if (hasNewTrack)
                PlayDetectionSound();

            RemoveExpiredTracks(frame.DwellId, currentChannelId);

            if (SelectedTrack == null && Tracks.Count > 0)
                SelectedTrack = Tracks[0];
        }

        private AircraftTrack FindTrack(string trackId)
        {
            if (string.IsNullOrWhiteSpace(trackId))
                return null;

            _tracksById.TryGetValue(trackId, out AircraftTrack track);
            return track;
        }

        private AircraftTrack CreateTrack(string trackId)
        {
            return new AircraftTrack
            {
                Id = trackId,
                Name = trackId,
                Type = "Detection",
                IsFriendly = true
            };
        }

        private void AddTrack(AircraftTrack track)
        {
            Tracks.Add(track);
            _tracksById[track.Id] = track;
        }

        private void RemoveExpiredTracks(uint currentDwellId, int currentChannelId)
        {
            for (int i = Tracks.Count - 1; i >= 0; i--)
            {
                AircraftTrack track = Tracks[i];
                if (track == null || string.IsNullOrWhiteSpace(track.Id))
                    continue;

                if (track.ChannelId != currentChannelId)
                    continue;

                if (!_trackLastMeasurementDwellId.TryGetValue(track.Id, out uint lastMeasuredDwellId))
                {
                    RemoveTrackAt(i, track);
                    continue;
                }

                bool dwellSequenceRestarted = currentDwellId < lastMeasuredDwellId;
                uint maxRetainedDwellGap = TrackRetentionMissedChannelVisits * TrackChannelCycleLength;
                if (dwellSequenceRestarted || currentDwellId - lastMeasuredDwellId > maxRetainedDwellGap)
                    RemoveTrackAt(i, track);
            }
        }

        private void RemoveTrackAt(int index, AircraftTrack track)
        {
            if (SelectedTrack == track)
                SelectedTrack = null;

            Tracks.RemoveAt(index);
            _tracksById.Remove(track.Id);
            _trackLastMeasurementUtc.Remove(track.Id);
            _trackLastMeasurementDwellId.Remove(track.Id);
            _kalmanTrackFilterService.Remove(track.Id);
        }

        private void UpdateTrack(AircraftTrack track, RadarSignalTarget target, int sweepSectorIndex, uint dwellId, int channelId)
        {
            double radius = target.DistanceMeters / OperationRadar.MaxDetectionRangeMeters * OperationRadar.PlotRadiusPixels;
            double phiRad = target.PhiDeg * Math.PI / 180.0;
            double rawX = OperationRadar.PlotCenterX + Math.Sin(phiRad) * radius;
            double rawY = OperationRadar.PlotCenterY - Math.Cos(phiRad) * radius;
            double displayX = rawX;
            double displayY = rawY;
            double velocityX = 0.0;
            double velocityY = 0.0;
            DateTime timestampUtc = DateTime.UtcNow;

            if (IsKalmanFilterEnabled)
            {
                KalmanTrackFilterService.FilterResult filtered = _kalmanTrackFilterService.Apply(
                    track.Id,
                    rawX,
                    rawY,
                    timestampUtc);

                displayX = filtered.X;
                displayY = filtered.Y;
                velocityX = filtered.VelocityX;
                velocityY = filtered.VelocityY;
            }

            _trackLastMeasurementUtc[track.Id] = timestampUtc;
            _trackLastMeasurementDwellId[track.Id] = dwellId;
            track.ChannelId = channelId;
            UpdateTrackDisplay(
                track,
                displayX,
                displayY,
                velocityX,
                velocityY,
                target.ThetaDeg,
                target.RadialSpeedMetersPerSecond,
                sweepSectorIndex);
            track.AppendTrailMarker(track.X, track.Y, track.IsFriendly, dwellId, MaxTrackTrailPointCount, MinTrackTrailPointDistancePixels);
        }

        private void TrackPredictionTimer_Tick(object sender, EventArgs e)
        {
            if (!IsKalmanFilterEnabled || Tracks.Count == 0)
                return;

            DateTime nowUtc = DateTime.UtcNow;
            foreach (AircraftTrack track in Tracks)
            {
                if (track == null || string.IsNullOrWhiteSpace(track.Id))
                    continue;

                if (!_trackLastMeasurementUtc.TryGetValue(track.Id, out DateTime lastMeasurementUtc))
                    continue;

                if (nowUtc - lastMeasurementUtc > _trackPredictionHoldDuration)
                    continue;

                if (!_kalmanTrackFilterService.TryPredict(track.Id, nowUtc, out KalmanTrackFilterService.FilterResult predicted))
                    continue;

                UpdateTrackDisplay(
                    track,
                    predicted.X,
                    predicted.Y,
                    predicted.VelocityX,
                    predicted.VelocityY,
                    track.AngleThetaDeg,
                    track.RadialSpeedMetersPerSecond,
                    track.SweepSectorIndex);
            }
        }

        private void UpdateTrackDisplay(
            AircraftTrack track,
            double displayX,
            double displayY,
            double velocityX,
            double velocityY,
            double thetaDeg,
            double radialSpeedMetersPerSecond,
            int sweepSectorIndex)
        {
            double deltaX = displayX - OperationRadar.PlotCenterX;
            double deltaY = OperationRadar.PlotCenterY - displayY;
            double filteredRadius = Math.Sqrt((deltaX * deltaX) + (deltaY * deltaY));
            double filteredDistanceMeters = filteredRadius / OperationRadar.PlotRadiusPixels * OperationRadar.MaxDetectionRangeMeters;
            double filteredPhiDeg = Math.Atan2(deltaX, deltaY) * 180.0 / Math.PI;
            if (filteredPhiDeg < 0.0)
                filteredPhiDeg += 360.0;

            double headingDeg = filteredPhiDeg;
            double velocityMagnitude = Math.Sqrt((velocityX * velocityX) + (velocityY * velocityY));
            if (velocityMagnitude > 0.01)
            {
                headingDeg = Math.Atan2(velocityX, -velocityY) * 180.0 / Math.PI;
                if (headingDeg < 0.0)
                    headingDeg += 360.0;
            }

            track.DistanceMeters = filteredDistanceMeters;
            track.RadialSpeedMetersPerSecond = radialSpeedMetersPerSecond;
            track.AngleThetaDeg = thetaDeg;
            track.AnglePhiDeg = filteredPhiDeg;
            track.X = displayX;
            track.Y = displayY;
            track.Velocity = Math.Abs(radialSpeedMetersPerSecond) * 1.94384;
            track.HeadingDeg = headingDeg;
            track.SweepSectorIndex = sweepSectorIndex;
        }

        private static int GetSweepSectorIndex(double phiDeg)
        {
            double normalized = phiDeg % 360.0;
            if (normalized < 0.0)
                normalized += 360.0;

            return (int)Math.Round(normalized, MidpointRounding.AwayFromZero);
        }

        private static int GetTrackChannelId(RadarSignalFrame frame)
        {
            RadarSignalTarget firstTarget = frame?.Targets?.Find(target => target != null && target.ChannelId > 0);
            if (firstTarget != null)
                return firstTarget.ChannelId;

            return DwellChannelMapper.GetChannelId(frame?.PhiDeg ?? 0.0);
        }
    }
}
