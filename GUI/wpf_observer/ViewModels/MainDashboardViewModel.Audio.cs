using System;
using System.IO;
using System.Media;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        private static SoundPlayer CreateDetectionSoundPlayer()
        {
            try
            {
                string soundDir = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "Resources", "Sound");
                if (!Directory.Exists(soundDir))
                    return null;

                string[] wavFiles = Directory.GetFiles(soundDir, "*.wav");
                if (wavFiles.Length == 0)
                    return null;

                var player = new SoundPlayer(wavFiles[0]);
                player.LoadAsync();
                return player;
            }
            catch
            {
                return null;
            }
        }

        private void PlayDetectionSound()
        {
            try
            {
                DateTime now = DateTime.UtcNow;
                if (now - _lastDetectionSoundUtc < DetectionSoundCooldown)
                    return;

                _lastDetectionSoundUtc = now;
                _detectionSoundPlayer?.Play();
            }
            catch
            {
            }
        }
    }
}
