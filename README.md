# EEC 0.1.0

**한국어** | [English](README.en.md)

EEC는 macOS용 아날로그 콘솔 서밍 에뮬레이션입니다. 두 개의 플러그인으로 구성되어 있으며, 각 트랙에 `EEC`를 걸고 믹스 버스에 `EEC Bus`를 겁니다. 링크된 인스턴스들은 하나의 가상 콘솔을 공유하므로, 각 채널의 레벨이 다른 채널의 헤드룸에 영향을 주고 인접한 채널 스트립 간 크로스토크가 발생합니다.

캐릭터 프로파일은 자체적으로 설계한 1차 버전이며, 실제 하드웨어 콘솔을 측정해 모델링한 것은 아닙니다.

![EEC channel strip](docs/eec-ui-channel.png)

![EEC Bus](docs/eec-ui-bus.png)

위 이미지는 링크에 7개의 가상 채널이 연결된 상태에서 실제 에디터를 오프스크린 렌더링한 결과입니다.

## 다운로드

**[최신 릴리스 다운로드](https://github.com/EEF-SOWA/EEC/releases/latest)**

| 플랫폼 | 파일 | 포맷 |
| --- | --- | --- |
| macOS (Apple silicon, macOS 15 이상) | `EEC-macOS.zip` | VST3, AU, Standalone |
| Windows x64 | `EEC-Windows-x64.zip` | VST3, Standalone |

설치 방법은 ZIP에 들어 있는 `INSTALL.txt`를 참고하세요. macOS 빌드는 ad-hoc 서명만 되어 있고 공증되지 않아 처음 실행할 때 차단될 수 있습니다. Windows 빌드는 GitHub Actions에서 자동으로 빌드하며, DAW에서 테스트하지 않았습니다.

## 지원 포맷 및 요구 사항

- VST3, AU, Standalone
- macOS 11 이상 (배포 타깃 기준). 기본 빌드는 빌드 머신의 아키텍처를 타깃으로 합니다.
- 모노 또는 스테레오 (입출력 채널 수 일치)
- 48 kHz 기준 35샘플 레이턴시 (호스트에 보고됨)

## 신호 경로

1. **Drive** 게인: 오토 메이크업이 적용되어 레벨보다는 음색 변화에 집중합니다.
2. **Transformer** 저역대 새추레이션 (Iron, Punch, Tube)
3. **Line amp**: ADAA(antiderivative antialiasing)가 적용된 바이어스 tanh 스테이지. 현재 채널과 링크된 채널들의 레벨이 커질수록 헤드룸이 줄어듭니다.
4. **Presence 및 bandwidth** 필터: 여기까지 2x 오버샘플링 구간입니다.
5. **Coupling capacitor** 하이패스, 노이즈, 험(hum), 출력 트림
6. 인접한 양옆 채널 번호에서 유입되는 **Crosstalk** (`EEC` 전용)

채널 번호를 시드로 사용해 미세한 부품 편차를 부여하므로 각 스트립이 조금씩 다른 개체처럼 동작합니다(72개 채널에 걸쳐 약 +/-0.2 dB의 게인 편차). `EEC Bus`는 동일한 코어를 사용하며 링크된 채널 수에 따라 노이즈 플로어가 올라가고, 크로스토크에는 참여하지 않습니다.

## 조작법

| 컨트롤 | 기능 |
| --- | --- |
| CHARACTER | Pure, E-Series, Iron, Punch, Tube 중 선택 |
| DRIVE | 라인 앰프 입력 게인, 캐릭터에 따라 최대 12, 15, 또는 18 dB |
| INTERACTION | 콘솔 부하와 크로스토크가 이 스트립에 영향을 미치는 정도 (0 ~ 100 %) |
| OUTPUT | 출력 트림 (-12 ~ +12 dB) |
| CHANNEL | Auto 또는 1 ~ 72. Auto는 비어 있는 가장 낮은 번호를 배정하며 세션과 함께 저장됩니다 |
| LINK | 이 인스턴스를 공유 콘솔에 연결 |

| 표시기 | 의미 |
| --- | --- |
| CONSOLE LOAD | `EEC`: 다른 채널들로부터의 부하. `EEC Bus`: 링크된 채널이 8개일 때 100 % |
| POSITION | 현재 스트립(주황), 이 채널로 크로스토크가 유입될 수 있는 인접 스트립 2개(초록), 링크 수 표시 |
| CHANNELS | `EEC Bus` 전용: 링크된 채널 수 |
| OUT dBFS | 피크 홀드가 포함된 출력 피크 미터. 클립 램프는 미터를 클릭할 때까지 유지됩니다 |

Shift 키를 누른 채 드래그하면 미세 조절이 가능하며, 노브를 더블 클릭하면 기본값으로 초기화됩니다.

## 빌드 및 테스트

CMake 3.22 이상, Ninja, Xcode Command Line Tools가 필요합니다. CMake가 JUCE 8.0.9와 eon-platform을 자동으로 다운로드합니다.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

빌드된 플러그인은 `build/EEC_artefacts/Release`와 `build/EEC_Bus_artefacts/Release`에 생성되며 자동으로 설치되지는 않습니다.

- `-DEEC_EDITION=DEMO`: 캐릭터 2종이 포함된 데모 에디션을 빌드합니다. 별도의 이름과 플러그인 코드를 사용합니다.
- `-DEEC_BUILD_PLUGINS=OFF`: JUCE 없이 DSP 코어와 테스트만 빌드합니다.

호스트 없이 패널 이미지를 렌더링하려면:

```sh
./build/eec_preview_channel_artefacts/Release/eec_preview_channel panel.png
```

## 검증

2026-12-27 Apple silicon Mac에서 확인:

- DSP, 레지스트리, 링크 테스트 및 오프스크린 UI 검사 2종 통과
- 두 VST3 플러그인 모두 에디터 테스트를 포함해 `pluginval` strictness 10 통과

이 빌드에 대한 `auval`, 호스트 세션 테스트 및 청취 테스트는 아직 수행하지 않았습니다.

## 알려진 제한 사항

- 프리릴리스 소프트웨어입니다. Developer ID 서명 및 공증(notarization)이 되어 있지 않습니다.
- LINK가 켜져 있으면 크로스토크가 1블록 늦게 도착하며 호스트의 처리 순서에 영향을 받으므로, 두 번 렌더링한 결과가 미세하게 다를 수 있습니다. 재현 가능한 렌더링이 필요하면 LINK를 끄세요.
- 트랙을 복제하면 채널 번호도 함께 복사되어 동일한 스트립이 두 개 생깁니다.
- `EEC Bus`에는 아직 전용 서밍 앰프 튜닝이 적용되어 있지 않습니다.
- UI는 시스템 폰트를 사용합니다.
- Windows 환경은 테스트되지 않았습니다.

## 라이선스

EEC는 GNU Affero General Public License v3.0(AGPLv3) 라이선스를 따릅니다. 전문은 [LICENSE](LICENSE)를 참고하세요. EEC는 JUCE 8(AGPLv3)과 eon-platform(MIT)을 기반으로 빌드됩니다.
