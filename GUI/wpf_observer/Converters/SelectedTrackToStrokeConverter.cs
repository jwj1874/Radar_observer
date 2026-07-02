using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Globalization;
using System.Windows.Data;
using System.Windows.Media;
using wpf_observer.Models;

namespace wpf_observer.Converters
{
    public class SelectedTrackToStrokeConverter : IMultiValueConverter
    {
        public object Convert(object[] values, Type targetType, object parameter, CultureInfo culture)
        {
            if (values.Length < 2)
                return Brushes.Black;

            var currentTrack = values[0] as AircraftTrack;
            var selectedTrack = values[1] as AircraftTrack;

            if (currentTrack != null && selectedTrack != null && ReferenceEquals(currentTrack, selectedTrack))
                return Brushes.Yellow;

            return Brushes.Black;
        }

        public object[] ConvertBack(object value, Type[] targetTypes, object parameter, CultureInfo culture)
        {
            throw new NotImplementedException();
        }
    }
}