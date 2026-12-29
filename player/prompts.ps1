$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
Add-Type -AssemblyName System.Speech
$s=New-Object System.Speech.Synthesis.SpeechSynthesizer
try {
  $s.SelectVoice('Microsoft Huihui Desktop')
  $fmt=New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(16000,[System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,[System.Speech.AudioFormat.AudioChannel]::Mono)
  New-Item prompts -ItemType Directory -Force | Out-Null
  foreach($line in Get-Content voice.txt -Encoding UTF8){
    $id,$phrase=$line -split ' ',2
    $s.SetOutputToWaveFile((Join-Path $PWD "prompts\$id.wav"),$fmt)
    $s.Speak($phrase)
    $s.SetOutputToNull()
  }
} finally { $s.Dispose() }
Compress-Archive -Path prompts -DestinationPath speech.zip -Force
