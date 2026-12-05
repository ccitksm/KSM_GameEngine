# 에셋 넣는 법

아래 경로에 정해진 파일명으로 넣기만 하면 코드 수정 없이 바로 적용된다. 파일이 없으면 지금처럼 와이어프레임/무음으로 조용히 폴백된다.

```
samples/assets/
  background.png              배경 이미지 (1장, 넉넉히 큰 사이즈 권장)
  platform.png                 발판 텍스처
  characters/
    round.png                  CharacterKind_Round
    triangle_head.png          CharacterKind_TriangleHead
    blocky.png                 CharacterKind_Blocky
  sounds/
    drop.wav                   드롭하는 순간
    land.wav                   턴이 조용히 정착될 때
    gameover.wav                게임오버 순간
```

## 캐릭터 이미지 관련 주의사항

- **투명 배경 PNG**(알파 채널 필수). 알파값으로 충돌 범위를 자동으로 뽑는다.
- 캐릭터 둘레에 여백 없이 **타이트하게 크롭**해서 넣을 것 — 이미지 전체 바운딩박스가 그대로 스프라이트 크기가 된다.
- 충돌 모양은 알파 실루엣의 **볼록 껍질(convex hull)** 로 근사한다. 즉 오목하게 들어간 부분(팔 벌린 사이, 다리 사이 등)은 무시되고 볼록하게 채워진다. 전체적으로 둥글둥글한 실루엣일수록 실제 모양과 거의 일치하고, 손발이 몸통에서 많이 떨어져 나온 모양일수록 충돌 범위가 그림보다 좀 더 넓게 잡힌다.
- 해상도는 특별히 제한 없음(내부적으로 세로 1.3유닛에 맞춰 스케일).

## 사운드 관련 주의사항

- **WAV만 지원**(Windows `PlaySound` 기반이라 mp3/ogg 불가).

## 캐릭터 애셋이 없을 때

파일이 없는 `CharacterKind`는 `Character.cpp`의 절차적 도형(박스+원/박스+삼각형 등)으로 자동 대체된다.
