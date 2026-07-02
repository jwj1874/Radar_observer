using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows.Media;

namespace wpf_observer.Models
{
    public class AnalysisTrackPath : INotifyPropertyChanged
    {
        private bool _isSelected;

        public int ChannelId { get; set; }

        public string TrackId { get; set; }

        public PointCollection PolylinePoints { get; set; } = new PointCollection();

        public ObservableCollection<AnalysisTrackPoint> Points { get; } = new ObservableCollection<AnalysisTrackPoint>();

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
