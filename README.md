# RTSpeech - Real-Time Speech to Text Converter

C++과 Whisper 모델을 활용한 실시간 음성-텍스트 변환 TUI 프로그램입니다.
C++ 멘토링 학생들을 위한 교육 프로젝트로 객체지향 프로그래밍, STL, 템플릿을 활용합니다.

## 주요 기능

- 📁 디렉터리 탐색 및 음성 파일 선택
- 🌐 다국어 지원 (영어, 한국어)
- ⏳ 실시간 처리 진행바
- 📝 실시간 텍스트 전사 스크롤 뷰
- 💾 다양한 형식으로 저장 (TXT, SRT, JSON)

## 기술 스택

### 핵심 기술
- **C++17**: 현대적인 C++ 표준
- **Whisper.cpp**: OpenAI Whisper 모델의 C++ 구현
- **NCurses**: Terminal UI 라이브러리

### 설계 패턴
- **Singleton Pattern**: TUIManager
- **Observer Pattern**: 이벤트 처리 (템플릿 활용)
- **Strategy Pattern**: TranscriptionEngine 교체 가능
- **PIMPL Idiom**: WhisperWrapper 구현 은닉

### STL 활용
- `std::vector`: 파일 목록 관리
- `std::map`: 확장자 필터, 위젯 관리
- `std::list`: 최근 파일 목록
- `std::algorithm`: 정렬, 검색
- `std::filesystem`: 파일 시스템 작업

### 템플릿 활용
- `Observable<EventType>`: 제네릭 옵저버 패턴
- `TranscriptionResult<TextType>`: 다양한 텍스트 타입 지원
- `ProgressBar<ValueType>`: 제네릭 진행바
- `CircularBuffer<T>`: 템플릿 기반 순환 버퍼

## 프로젝트 구조

```
rtspeech/
├── src/
│   ├── core/           # 핵심 비즈니스 로직
│   │   ├── AudioProcessor.*     # 오디오 처리
│   │   ├── WhisperWrapper.*     # Whisper 모델 래퍼
│   │   └── TranscriptionManager.*  # 전사 관리
│   ├── ui/             # TUI 인터페이스
│   │   ├── TUIManager.*         # TUI 매니저 (Singleton)
│   │   ├── FileExplorer.*       # 파일 탐색기 위젯
│   │   ├── ProgressBar.*        # 진행바 위젯
│   │   └── ScrollableTextView.* # 스크롤 텍스트 뷰
│   ├── utils/          # 유틸리티
│   │   └── Observer.h           # 옵저버 패턴 템플릿
│   └── models/         # 데이터 모델
│       └── AudioFile.*          # 오디오 파일 정보
└── resources/
    └── models/         # Whisper 모델 파일
```

## 빌드 방법

### 사전 요구사항

1. **컴파일러**: C++17 지원 (GCC 7+, Clang 5+, MSVC 2017+)
2. **CMake**: 3.16 이상
3. **NCurses**: TUI 라이브러리

#### macOS
```bash
brew install cmake ncurses
```

#### Ubuntu/Debian
```bash
sudo apt-get install cmake libncurses5-dev libncursesw5-dev
```

### Whisper.cpp 설치

```bash
# whisper.cpp 클론
cd lib/
git clone https://github.com/ggerganov/whisper.cpp.git
cd whisper.cpp

# 빌드
mkdir build && cd build
cmake ..
make
```

### Whisper 모델 다운로드

```bash
# base 모델 다운로드 (약 140MB)
cd resources/models/
wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin

# 또는 작은 모델 (약 40MB)
wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.bin
```

### 프로젝트 빌드

```bash
# 프로젝트 루트에서
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## 실행 방법

```bash
./build/rtspeech
```

### 키보드 단축키

- `↑/↓`: 파일 선택 이동
- `Enter`: 파일/디렉터리 선택
- `Tab`: 위젯 간 포커스 이동
- `L`: 언어 선택
- `H`: 숨김 파일 표시 토글
- `F1`: 도움말
- `Q`: 종료

## 교육적 특징

### 1. 객체지향 프로그래밍
- **캡슐화**: private 멤버와 public 인터페이스
- **상속**: Widget 기반 클래스 계층구조
- **다형성**: 가상 함수와 인터페이스
- **추상화**: 인터페이스를 통한 구현 은닉

### 2. STL 라이브러리 활용
```cpp
// 파일 필터링 예제 (algorithm 활용)
std::vector<FileEntry> filtered;
std::copy_if(entries.begin(), entries.end(),
    std::back_inserter(filtered),
    [this](const FileEntry& e) { return passesFilter(e); });

// 정렬 예제
std::sort(entries.begin(), entries.end(),
    [](const FileEntry& a, const FileEntry& b) {
        return a.displayName < b.displayName;
    });
```

### 3. 템플릿 프로그래밍
```cpp
// 제네릭 옵저버 패턴
template<typename EventType>
class Observable {
    void notify(const EventType& event);
};

// 타입 안전한 진행바
template<typename ValueType>
class ProgressBar : public Widget {
    void setValue(ValueType value);
};
```

## 확장 가능성

- **다른 음성 인식 엔진 추가**: ITranscriptionEngine 인터페이스 구현
- **새로운 UI 위젯**: Widget 클래스 상속
- **추가 출력 형식**: TranscriptionResult에 메서드 추가
- **플러그인 시스템**: 동적 라이브러리 로딩

## 라이선스

교육 목적 프로젝트입니다.

## 기여

C++ 학습자들의 기여를 환영합니다!
- 코드 리뷰
- 버그 수정
- 기능 추가
- 문서 개선