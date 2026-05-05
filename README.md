# Companion AI

Companion AI is a real-time Unreal Engine 5 embodied AI project where conversation becomes body language.

The system is built around a Brain-Body architecture: user input is sent through an AI response layer, then the character selects gestures, reactions, idle states, and conversational body language in real time.

## Core Features

- Unreal Engine 5 project
- Real-time AI companion interaction
- Brain-Body response architecture
- Gesture selection based on conversation meaning
- Listening, thinking, speaking, reacting, and idle presence states
- Modular C++ components for AI client, conversation flow, signals, and action direction

## Main Components

- `CompanionAIClientComponent`
- `CompanionConvFlowComponent`
- `ConvBodyDirectorComponent`
- `GoldenActionDirectorComponent`
- `RealtimeSignalsComponent`
- `CompanionAIIntentTypes`

## Security

Production AI keys and private backend credentials are not included in this repository.

Any AI endpoint should be configured through a secure backend or private local project settings, not hardcoded into public client code.

## Notes

This repository contains Unreal Engine source code and project configuration for Companion AI.

