# PAJAKORVA EQ – Windows VST3

Tämä kansio sisältää PAJAKORVA EQ -pluginin lähdekoodin ja rakennusmääritykset.

## Helpoin tapa rakentaa Windowsissa

1. Asenna **Visual Studio 2022** ja valitse asennuksessa työkuorma **Desktop development with C++**.
2. Asenna **CMake** (jos se ei jo sisälly Visual Studio -asennukseen).
3. Pura tämä ZIP tavalliseen kansioon, esimerkiksi `C:\PAJAKORVA_EQ`.
4. Kaksoisklikkaa `build-windows.bat`.
5. Ensimmäisellä kerralla CMake hakee JUCE 8.0.6 -lähdekoodin verkosta automaattisesti.
6. Kun käännös onnistuu, VST3 löytyy kansiosta:
   `build\PAJAKORVA_EQ_artefacts\Release\VST3\PAJAKORVA EQ.vst3`

Käännetty `.vst3`-paketti voidaan asentaa kopioimalla se Windowsin VST3-kansioon:
`C:\Program Files\Common Files\VST3`

Käynnistä FL Studio uudelleen ja tee pluginien uusi haku.

## GitHub Actions -rakennus

Projektissa on myös `.github/workflows/build-windows.yml`. Kun lähdekoodi on GitHub-repossa, workflow voidaan käynnistää Actions-välilehdeltä (`Build PAJAKORVA EQ VST3`). Onnistuneen ajon jälkeen valmis VST3 löytyy ajon Artifacts-kohdasta.

## Kuvat

Päät (taustan hahmot), Pajakorva Boyz -logo ja possu-säätönuppi ovat kansiossa `assets/` (head.png, logo.png, pig.png). CMake pakkaa ne pluginin sisään (`juce_add_binary_data`), joten erillisiä tiedostoja ei tarvitse jakaa. Kuvan voi vaihtaa korvaamalla tiedoston samalla nimellä ja rakentamalla uudelleen.

## Huomio

Tämä paketti sisältää lähdekoodin ja rakennusmääritykset. VST3-binaaria ei ole vielä vahvistettu rakennetuksi tässä ympäristössä. Ensimmäinen käännös tarvitsee internet-yhteyden JUCE-lähdekoodin lataamiseen sekä Visual Studio C++ -kääntäjän.
