---
description: This document lists the guided workflows available for orchestrating multiple Antigravity skills.
---

📟 Embedded & Firmware
📟 Embedded V-Model Development (embedded-v-model-dev)
임베디드 소프트웨어를 위한 V-Model 기반의 순차적 TDD 개발 프로세스
Phase 순서대로 진행해야고 진행할때 skills에 있는 스킬들을 최소 한 개 이상 사용해야할 것
각 Artifact들은 docs/에 기록해야함

Outcome: 고신뢰성 임베디드 소스 코드, 설계 다이어그램, 단위 테스트, CI/CD 파이프라인 및 AppImage 패키지.

🏁 Phase 0: Discovery & Brainstorming
프로젝트의 모호함을 제거하고 고위험 설계를 검증합니다.

Skills: brainstorming, multi-agent-brainstorming
Artifact: Requirements Specification, Decision Log.
📐 Phase 1: Requirements & Design
상세 분석 및 시각화된 설계를 도출합니다.

Skills: concise-planning, mermaid-expert, senior-architect, arm-cortex-expert
Artifact: Sequence/State Diagrams, System Architecture (C4).
🛠️ Phase 2: TDD & Implementation
"The Iron Law"를 준수하며 코드를 구현합니다.

Skills: test-driven-development, tdd-orchestrator, tdd-workflows-tdd-red, tdd-workflows-tdd-green, tdd-workflows-tdd-refactor, unit-testing-test-generate, pypict-skill, c-pro, clean-code, memory-safety-patterns
Artifact: Verified Source Code, Unit Tests.
🔍 Phase 3: Quality & Debugging
근본 원인을 분석하고 전수 감사를 통해 품질을 확보합니다.

Skills: systematic-debugging, git-pushing, create-pr, code-review-checklist, lint-and-validate, production-code-audit
Artifact: Pull Request, Lint Reports, Audit Result.
🚀 Phase 4: CI/CD & Verification
빌드 자동화 및 실증적 검증을 완료합니다.

Skills: cicd-automation-workflow-automate, github-actions-templates, bash-pro, bats-testing-patterns, verification-before-completion, deployment-procedures
Artifact: Build Pipeline, AppImage, Verification Report.