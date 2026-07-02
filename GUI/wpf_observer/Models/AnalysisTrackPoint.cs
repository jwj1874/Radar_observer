using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace wpf_observer.Models
{
    public class AnalysisTrackPoint : INotifyPropertyChanged
    {
        private bool _isSelected;

        public uint DwellId { get; set; }

        public int ChannelId { get; set; }

        public string TrackId { get; set; }

        public double X { get; set; }

        public double Y { get; set; }

        public double DistanceMeters { get; set; }

        public double PhiDeg { get; set; }

        public bool IsSelected
        {
            get => _isSelected;
            set
            {
                if (_isSelected == value)
                    return;

                _isSelected = value;
                OnPropertyChanged();
            }
        }

        public event PropertyChangedEventHandler PropertyChanged;

        protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
