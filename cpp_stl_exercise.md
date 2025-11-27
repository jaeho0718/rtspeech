# C++ 템플릿, 람다, STL 빈칸 연습 문제

---

## 문제 1: 람다 함수 기본 문법

### 코드 (main.cpp:140-142)

```cpp
// 파일 선택 상태 핸들러 등록
tui.registerStateHandler(UIState::FILE_SELECTION, /* __(1)__ */);
```

### 빈칸 설명

**(1)**: 매개변수가 없고 `handleFileSelection(tui)`를 호출하는 람다 함수를 작성하세요.
- `this`와 `tui`를 캡처해야 합니다
- 매개변수는 없습니다
- 반환값은 없습니다

### 정답

```cpp
[this, &tui]() {
    handleFileSelection(tui);
}
```

### 해설

- **캡처 리스트 `[this, &tui]`**:
  - `this`: 현재 객체의 멤버 함수 `handleFileSelection`에 접근하기 위해 캡처
  - `&tui`: 외부 변수 `tui`를 참조로 캡처 (복사 비용 절약)
- **`()`**: 매개변수가 없음을 나타냄
- **`{}`**: 람다 본문에서 실제 동작 정의

---

## 문제 2: STL queue를 활용한 작업 처리 로직

### 코드 (TranscriptionManager.cpp:139-146)

```cpp
// 작업 큐 선언 (헤더)
std::queue<std::filesystem::path> taskQueue;

// 워커 루프 - 큐에서 작업을 꺼내 처리
void TranscriptionManager::workerLoop() {
    while (!shouldStop.load()) {
        std::unique_lock<std::mutex> lock(queueMutex);

        // 조건 변수 대기 (큐가 비어있지 않거나 종료 신호가 올 때까지)
        queueCV.wait(lock, [this]() {
            return !taskQueue.empty() || shouldStop.load();
        });

        if (shouldStop.load()) {
            break;
        }

        /* __(1)__ */
    }
}
```

### 빈칸 설명

**(1)**: 큐에서 파일을 꺼내 처리하는 로직을 작성하세요.
- 큐가 비어있지 않은지 확인
- 큐의 맨 앞 요소를 가져와 `file` 변수에 저장
- 큐에서 해당 요소를 제거
- lock을 해제한 후 `processFileInternal(file)` 호출

### 정답

```cpp
if (!taskQueue.empty()) {
    auto file = taskQueue.front();
    taskQueue.pop();
    lock.unlock();

    processFileInternal(file);
}
```

### 해설

- **`empty()`**: 큐가 비어있는지 확인
- **`front()`**: 큐의 맨 앞 요소를 반환 (제거하지 않음)
- **`pop()`**: 큐의 맨 앞 요소를 제거 (반환하지 않음)
- **주의**: `pop()`은 요소를 반환하지 않으므로 반드시 `front()`로 먼저 값을 가져온 후 `pop()` 호출
- **lock.unlock()**: 파일 처리는 시간이 오래 걸리므로 락을 먼저 해제하여 다른 스레드가 큐에 접근할 수 있게 함

---

## 문제 3: 람다 comparator를 활용한 정렬

### 코드 (FileExplorer.cpp:212-239)

```cpp
void FileExplorer::sortEntries(SortBy criteria, bool ascending) {
    /* __(1)__ */ {
        // 디렉터리가 항상 먼저 오도록
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory;
        }

        bool result = false;
        switch (criteria) {
            case SortBy::NAME:
                result = a.displayName < b.displayName;
                break;
            case SortBy::SIZE:
                result = a.size < b.size;
                break;
            case SortBy::DATE:
                result = a.lastModified < b.lastModified;
                break;
            case SortBy::EXTENSION:
                result = getExtension(a.path) < getExtension(b.path);
                break;
        }

        return ascending ? result : !result;
    };

    /* __(2)__ */
}
```

### 빈칸 설명

**(1)**: 람다 함수의 선언부를 작성하세요.
- `comparator`라는 이름의 변수에 람다를 저장
- `criteria`와 `ascending` 변수를 캡처
- 두 개의 `FileEntry` 객체를 const 참조로 받음 (매개변수 이름: `a`, `b`)

**(2)**: `entries` 벡터를 `comparator`를 사용하여 정렬하는 코드를 작성하세요.

### 정답

```cpp
// (1)
auto comparator = [criteria, ascending](const FileEntry& a, const FileEntry& b)

// (2)
std::sort(entries.begin(), entries.end(), comparator);
```

### 해설

- **캡처 리스트 `[criteria, ascending]`**: 정렬 기준과 오름차순/내림차순 정보를 값으로 캡처
- **매개변수 `(const FileEntry& a, const FileEntry& b)`**: 비교할 두 요소를 const 참조로 받음
- **`std::sort`**: `<algorithm>` 헤더에 정의, 세 번째 인자로 비교 함수(또는 람다) 전달 가능

---

## 문제 4: STL list를 활용한 최근 파일 관리

### 코드 (FileExplorer.cpp:199-209)

```cpp
// 멤버 변수 (헤더)
std::list<std::filesystem::path> recentFiles;
const size_t maxRecentFiles = 10;

// 최근 파일 추가 함수
void FileExplorer::addRecentFile(const std::filesystem::path& path) {
    /* __(1)__ */
}
```

### 빈칸 설명

**(1)**: 최근 파일 목록을 관리하는 로직을 작성하세요.
- 먼저 리스트에서 `path`와 동일한 기존 항목을 제거 (중복 방지)
- `path`를 리스트의 맨 앞에 추가
- 리스트 크기가 `maxRecentFiles`를 초과하면 맨 뒤 요소를 제거

### 정답

```cpp
// 중복 제거
recentFiles.remove(path);

// 앞에 추가
recentFiles.push_front(path);

// 최대 개수 제한
while (recentFiles.size() > maxRecentFiles) {
    recentFiles.pop_back();
}
```

### 해설

- **`std::list`**: 양방향 연결 리스트로 양 끝에서 O(1) 삽입/삭제 가능
- **`remove(value)`**: 값이 일치하는 모든 요소 제거 (list 전용 멤버 함수)
- **`push_front(value)`**: 맨 앞에 삽입 (가장 최근 파일이 맨 앞에 위치)
- **`pop_back()`**: 맨 뒤(가장 오래된) 요소 제거
- **vector와 차이점**: vector는 `remove()` 멤버 함수가 없어 `std::remove()` + `erase()` 조합 필요

---

## 문제 5: 템플릿과 find_if를 활용한 검색 구현

### 코드 (FileExplorer.cpp:241-251 변형)

```cpp
// FileEntry 구조체
struct FileEntry {
    std::filesystem::path path;
    std::string displayName;
    bool isDirectory;
    size_t size;
};

// 멤버 변수
std::vector<FileEntry> entries;

// 패턴으로 파일 검색
std::vector<FileEntry> FileExplorer::search(const std::string& pattern) const {
    std::vector<FileEntry> results;

    /* __(1)__ */

    return results;
}
```

### 빈칸 설명

**(1)**: `entries`에서 `displayName`에 `pattern`이 포함된 항목들을 `results`에 추가하는 로직을 작성하세요.
- `std::copy_if` 알고리즘 사용
- `std::back_inserter`를 사용하여 results에 추가
- 람다 함수로 조건 검사 (`displayName.find(pattern) != std::string::npos`이면 포함)

### 정답

```cpp
std::copy_if(entries.begin(), entries.end(),
    std::back_inserter(results),
    [&pattern](const FileEntry& entry) {
        return entry.displayName.find(pattern) != std::string::npos;
    });
```

### 해설

- **`std::copy_if(first, last, dest, pred)`**: 조건을 만족하는 요소만 복사
- **`std::back_inserter(container)`**: 컨테이너 끝에 요소를 추가하는 반복자 생성
- **`[&pattern]`**: pattern을 참조로 캡처하여 람다 내부에서 사용
- **`find() != npos`**: 문자열 내에 패턴이 존재하는지 확인하는 관용적 표현

---

## 요약 정리표

| 문제 | 주제 | 핵심 개념 |
|------|------|-----------|
| 1 | 람다 기본 문법 | 캡처 리스트 `[this, &var]`, 매개변수, 본문 |
| 2 | queue + 로직 구현 | `front()`, `pop()`, FIFO 처리 패턴 |
| 3 | sort + 람다 comparator | 사용자 정의 비교 함수, 다중 조건 정렬 |
| 4 | list + 로직 구현 | `remove()`, `push_front()`, `pop_back()` |
| 5 | copy_if + 람다 | `back_inserter`, 조건부 복사 알고리즘 |

---

## 참고: STL 컨테이너 비교

| 컨테이너 | 특징 | 주요 연산 |
|----------|------|-----------|
| `vector` | 연속 메모리, 랜덤 접근 O(1) | `push_back`, `[]`, `at` |
| `list` | 양방향 연결 리스트, 삽입/삭제 O(1) | `push_front`, `remove`, `splice` |
| `queue` | FIFO 어댑터 | `push`, `front`, `pop` |
| `stack` | LIFO 어댑터 | `push`, `top`, `pop` |
| `priority_queue` | 힙 기반 우선순위 큐 | `push`, `top`, `pop` |

---

## 참고: 람다 함수 문법

```cpp
[캡처](매개변수) -> 반환타입 { 본문 }
```

| 캡처 방식 | 의미 |
|-----------|------|
| `[=]` | 모든 외부 변수를 값으로 캡처 |
| `[&]` | 모든 외부 변수를 참조로 캡처 |
| `[x]` | x를 값으로 캡처 |
| `[&x]` | x를 참조로 캡처 |
| `[this]` | 현재 객체 포인터 캡처 |
| `[=, &x]` | 기본 값 캡처, x만 참조 캡처 |

---

## 참고: 주요 STL 알고리즘

| 알고리즘 | 용도 | 예시 |
|----------|------|------|
| `std::sort` | 정렬 | `sort(v.begin(), v.end(), comp)` |
| `std::find` | 값 검색 | `find(v.begin(), v.end(), value)` |
| `std::find_if` | 조건 검색 | `find_if(v.begin(), v.end(), pred)` |
| `std::copy_if` | 조건부 복사 | `copy_if(src.begin(), src.end(), dest, pred)` |
| `std::remove_if` | 조건부 제거 준비 | `remove_if(v.begin(), v.end(), pred)` |
| `std::count_if` | 조건 만족 개수 | `count_if(v.begin(), v.end(), pred)` |
