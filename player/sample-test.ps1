# Run only in a disposable reader-test directory.
$ErrorActionPreference="Stop"
New-Item -ItemType Directory sample | Out-Null
Copy-Item voice.wav sample/clip.wav
Copy-Item tempo.wav sample/next.wav
@'
<html><body><h1><a href="001.smil#tcp1">Chapter</a></h1>
<h2><a href="001.smil#tcp4">Two</a></h2>
<p><sent><span id="dtb1">one</span><span id="dtb2">two</span></sent></p>
<p id="dtb3">three</p><p id="dtb4">four</p></body></html>
'@ | Set-Content sample/ncc.html -Encoding UTF8
@'
<smil><body><seq>
<par id="tcp1"><text src="ncc.html#dtb1"/><audio src="clip.wav" clipBegin="0s"/></par>
<par id="tcp2"><text src="ncc.html#dtb2"/><seq>
<audio src="clip.wav" clip-begin="1s" clip-end="2s"/><audio src="clip.wav" clipEnd="3s"/>
</seq></par>
<par><text src="ncc.html#dtb3"/><seq><audio src="next.wav"/><audio src="clip.wav"/></seq></par>
<par id="tcp4"><text src="ncc.html#dtb4"/><audio src="next.wav"/></par>
<par><audio src="next.wav"/></par>
</seq></body></smil>
'@ | Set-Content sample/001.smil -Encoding UTF8
