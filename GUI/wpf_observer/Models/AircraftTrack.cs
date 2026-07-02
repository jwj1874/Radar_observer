using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace wpf_observer.Models
{
    public class AircraftTrack : INotifyPropertyChanged
    {
        private string _id;
        private string _name;//unknown
        private string _type;
        private double _x;
        private double _y;
        private double _velocity;
        private double _headingDeg;
        private bool _isFriendly;// 
        private double _distanceMeters;
        private double _radialSpeedMetersPerSecond;
        private double _angleThetaDeg;
        private double _anglePhiDeg;
        private int _channelId;
        private ObservableCollection<TrackTrailPoint> _trailMarkers = new ObservableCollection<TrackTrailPoint>();

        public string Id
        {
            get => _id;
            set { _id = value; OnPropertyChanged(); OnPropertyChanged(nameof(DisplayText)); }
        }

        public string Name
        {
            get => _name;
            set { _name = value; OnPropertyChanged(); OnPropertyChanged(nameof(DisplayText)); }
        }

        public string Type
        {
            get => _type;
            set { _type = value; OnPropertyChanged(); }
        }

        public double X
        {
            get => _x;
            set { _x = value; OnPropertyChanged(); }
        }

        public double Y
        {
            get => _y;
            set { _y = value; OnPropertyChanged(); }
        }

        public double Velocity
        {
            get => _velocity;
            set { _velocity = value; OnPropertyChanged(); }
        }

        public double HeadingDeg
        {
            get => _headingDeg;
            set { _headingDeg = value; OnPropertyChanged(); OnPropertyChanged(nameof(HeadingDirection16)); }
        }

        public bool IsFriendly
        {
            get => _isFriendly;
            set { _isFriendly = value; OnPropertyChanged(); OnPropertyChanged(nameof(AffiliationText)); }
        }

        public double DistanceMeters
        {
            get => _distanceMeters;
            set { _distanceMeters = value; OnPropertyChanged(); OnPropertyChanged(nameof(MapMetaLine)); }
        }

        public double RadialSpeedMetersPerSecond
        {
            get => _radialSpeedMetersPerSecond;
            set { _radialSpeedMetersPerSecond = value; OnPropertyChanged(); }
        }

        public double AngleThetaDeg
        {
            get => _angleThetaDeg;
            set { _angleThetaDeg = value; OnPropertyChanged(); OnPropertyChanged(nameof(MapMetaLine)); }
        }

        public double AnglePhiDeg
        {
            get => _anglePhiDeg;
            set { _anglePhiDeg = value; OnPropertyChanged(); }
        }

        public int ChannelId
        {
            get => _channelId;
            set { _channelId = value; OnPropertyChanged(); }
        }

        public ObservableCollection<TrackTrailPoint> TrailMarkers
        {
            get => _trailMarkers;
            set
            {
                _trailMarkers = value ?? new ObservableCollection<TrackTrailPoint>();
                OnPropertyChanged();
            }
        }

        public string DisplayText => $"{Name} ({Id})";
        public string AffiliationText => IsFriendly ? "FRIEND" : "HOSTILE / UNKNOWN";
        public string MapMetaLine => $"{DistanceMeters / 1000.0:0.0} km";
        public int SweepSectorIndex { get; set; }

        public string HeadingDirection16
        {
            get
            {
                string[] directions =
                {
                    "N", "NNE", "NE", "ENE",
                    "E", "ESE", "SE", "SSE",
                    "S", "SSW", "SW", "WSW",
                    "W", "WNW", "NW", "NNW"
                };

                double normalized = HeadingDeg % 360.0;
                if (normalized < 0)
                    normalized += 360.0;

                int index = (int)Math.Round(normalized / 22.5, MidpointRounding.AwayFromZero) % 16;
                return directions[index];
            }
        }

        public event PropertyChangedEventHandler PropertyChanged;

        protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }

        public void AppendTrailMarker(double x, double y, bool isFriendly, uint dwellId, int maxPointCount, double minDistancePixels)
        {
            if (_trailMarkers == null)
                _trailMarkers = new ObservableCollection<TrackTrailPoint>();

            if (_trailMarkers.Count > 0)
            {
                TrackTrailPoint lastPoint = _trailMarkers[_trailMarkers.Count - 1];
                double deltaX = lastPoint.X - x;
                double deltaY = lastPoint.Y - y;
                double distanceSquared = (deltaX * deltaX) + (deltaY * deltaY);
                if (distanceSquared < (minDistancePixels * minDistancePixels))
                    return;
            }

            _trailMarkers.Add(new TrackTrailPoint
            {
                X = x,
                Y = y,
                IsFriendly = isFriendly,
                DwellId = dwellId
            });

            while (_trailMarkers.Count > maxPointCount)
                _trailMarkers.RemoveAt(0);

            OnPropertyChanged(nameof(TrailMarkers));
        }
    }
}
