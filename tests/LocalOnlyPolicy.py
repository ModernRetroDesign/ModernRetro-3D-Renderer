#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Local runtime policy regression guard; no network operations or dependencies."""
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
NETWORK_CALL = re.compile(
    r'\b(?:WSAStartup|WSASocket[AW]?|socket|sendto|recvfrom|getaddrinfo|'
    r'WinHttp\w+|InternetOpen\w*|InternetConnect\w*|HttpSendRequest\w*|'
    r'URLDownloadToFile\w*|curl_easy_\w+|curl_multi_\w+|SDLNet_\w+|'
    r'avformat_network_init)\s*\(')
REMOTE_DEBUG_START = re.compile(r'nall::GDB::server\s*\.\s*open\s*\(')
NETWORK_INCLUDE = re.compile(
    r'#\s*include\s*[<"](?:(?:winsock2?|ws2tcpip|winhttp|wininet)(?:\.h)?|curl/[^>"]+|'
    r'asio[^>"]*|boost/asio[^>"]*|SDL3_net/[^>"]+)[>"]', re.I)
NETWORK_LINK = re.compile(r'\b(?:ws2_32|winhttp|wininet|libcurl|SDL3_net|Qt6::Network)\b', re.I)


def network_violations(source):
    # Conservative review guard. Does not attempt to prove arbitrary C++ behavior.
    return [m.group(0) for p in (NETWORK_CALL, NETWORK_INCLUDE, REMOTE_DEBUG_START) for m in p.finditer(source)]


class LocalOnlyPolicy(unittest.TestCase):
    def test_known_network_entry_points_are_rejected(self):
        for source in ('WSAStartup(2, &data);', 'socket(AF_INET, SOCK_STREAM, 0);',
                       '#include <winhttp.h>', 'curl_easy_perform(handle);',
                       'avformat_network_init();', 'SDLNet_CreateClient();',
                       'nall::GDB::server.open(1234, true);'):
            self.assertTrue(network_violations(source), source)
        self.assertFalse(network_violations('renderer.uploadSpriteTexture(image);'))
        self.assertFalse(network_violations('ArenaInput::connect(); // local gamepad'))

    def test_production_sources_have_no_known_network_client(self):
        failures = []
        for folder in ('src', 'include', 'adapters'):
            for path in (ROOT / folder).rglob('*'):
                if path.suffix in {'.cpp', '.hpp', '.c', '.h'}:
                    hits = network_violations(path.read_text(encoding='utf-8'))
                    if hits:
                        failures.append((str(path.relative_to(ROOT)), hits))
        self.assertEqual(failures, [])

    def test_no_application_network_link_dependencies(self):
        source = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
        for block in re.findall(r'target_link_libraries\([^)]*\)', source, re.S):
            self.assertIsNone(NETWORK_LINK.search(block), block)

    def test_decoder_remains_file_only(self):
        recipe = (ROOT / 'tools/build_ffmpeg_sdk.py').read_text(encoding='utf-8')
        self.assertIn("'--disable-network'", recipe)
        self.assertIn("'--enable-protocol=file'", recipe)
        decoder = (ROOT / 'src/cinematic/MediaDecoder.cpp').read_text(encoding='utf-8')
        self.assertIn('"protocol_whitelist", "file"', decoder)
        self.assertIn('avio_enum_protocols', decoder)
        self.assertIn('std::string_view(protocol) == "file"', decoder)
        self.assertLess(decoder.index('avio_enum_protocols'), decoder.index('avformat_open_input'))

    def test_catalog_labels_describe_capture_not_connectivity(self):
        for locale in ('en', 'es'):
            value = json.loads((ROOT / f'assets/ui/locales/{locale}.json').read_text(encoding='utf-8'))
            strings = {row['key']: row['value'] for row in value['strings']}
            self.assertNotRegex(strings['menu.capture'].lower(), r'offline|online|sin conexi[oó]n')
            self.assertIn('privacy.offline', strings)  # Retained preference/catalog key.
            if locale == 'en':
                self.assertEqual(strings['menu.capture'], 'Captured Scene Viewer')
                self.assertIn('Local-only', strings['privacy.offline'])
            else:
                self.assertEqual(value['review'], 'provisional-unreviewed')

    def test_display_labels_and_compatibility_identifiers(self):
        viewer = (ROOT / 'src/capture/OfflineViewer.cpp').read_text(encoding='utf-8')
        capture = (ROOT / 'src/capture/PresentationCaptureUi.cpp').read_text(encoding='utf-8')
        self.assertIn('SDL_CreateWindow("Captured Scene Viewer"', viewer)
        self.assertIn('"Captured Scene Editor###Offline scene inspector"', viewer)
        self.assertIn('"Scene Capture / screenshots"', capture)
        self.assertIn('"Enter Captured Photo Mode"', viewer)
        self.assertIn('"--record-offline"', viewer)
        self.assertIn('"offlineScene"', viewer)
        self.assertNotIn('SDL_CreateWindow("Offline', viewer)
        self.assertNotIn('Offline viewer closed', viewer)
        self.assertNotIn('"Offline capture / screenshots"', capture)


if __name__ == '__main__':
    unittest.main()
