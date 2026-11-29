# Third-party components

## JUCE 8.0.6

JUCE is fetched from https://github.com/juce-framework/JUCE at commit
`51a8a6d7aeae7326956d747737ccf1575e61e209`.
JUCE 8 is dual-licensed under the GNU AGPL v3 and commercial JUCE licences.
The repository's MIT licence covers original project code, not JUCE or the combined
binary's distribution obligations. Use JUCE under the appropriate licence before
distributing binaries; see https://juce.com/legal/juce-8-licence/ and JUCE's
`LICENSE.md`. This project does not supply a commercial JUCE licence.

## VST3 SDK

JUCE includes the VST3 SDK headers and supporting code. See
`modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt` in the pinned JUCE
checkout for the applicable Steinberg SDK licence and notices. VST is a trademark
of Steinberg Media Technologies GmbH. Ableton Live is a trademark of Ableton AG;
this project is independent of both companies.

## UnifrakturCook Bold

The bundled blackletter font is UnifrakturCook Bold, distributed under the SIL
Open Font License 1.1. Its complete copyright and licence notice is in
`assets/OFL-UnifrakturCook.txt`. The unmodified font is embedded into the plugin.
Source: https://github.com/google/fonts/tree/5026800714d07231937d92eb4cceabf06e05d74e/ofl/unifrakturcook

All mill scenery, relic controls, flesh, skull and sludge visuals are generated
procedurally by the project's own drawing code; no external artwork is required.
