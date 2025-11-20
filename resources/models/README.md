# Whisper Models

이 디렉터리에 Whisper 모델 파일을 다운로드하세요.

## 모델 다운로드

### Base 모델 (추천)
```bash
wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin
```

### 다른 모델들

- **Tiny** (75MB) - 가장 빠름, 정확도 낮음
  ```bash
  wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.bin
  ```

- **Small** (466MB) - 균형잡힌 성능
  ```bash
  wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.bin
  ```

- **Medium** (1.5GB) - 높은 정확도
  ```bash
  wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-medium.bin
  ```

- **Large** (2.9GB) - 최고 정확도, 느림
  ```bash
  wget https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large.bin
  ```

## 한국어 지원

모든 모델이 한국어를 지원합니다. 더 나은 한국어 인식을 위해서는 **small** 이상의 모델을 추천합니다.