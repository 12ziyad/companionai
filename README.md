# Companion AI

Companion AI is a real-time Unreal Engine 5 embodied AI project where conversation becomes body language.

The goal is not a chatbot with an avatar. The goal is a digital person that listens, thinks, replies, reacts, gestures, and maintains physical presence in a room.

## Core Idea

Most AI avatars feel fake because they trigger animations from simple keywords.

Companion AI uses a Brain-Body architecture:

User input
-> Conversation flow
-> AI response layer
-> Meaning / gesture context
-> Action validation
-> Animation director
-> MetaHuman body response

The system is designed to choose gestures based on meaning, not just words.

## Architecture Flow

User types message in Unreal
-> CompanionConvFlowComponent
-> CompanionAIClientComponent
-> Backend /chat endpoint
-> AI model response
-> replyText returned to Unreal
-> Bubble / typewriter UI
-> Gesture or action selection
-> GoldenActionDirectorComponent
-> MetaHuman animation response

## Main Systems

Conversation Brain:
Handles user input, backend requests, AI replies, request cancellation, and interruption flow.

Gesture Brain:
Chooses body actions based on conversation meaning, recent actions, cooldowns, and action metadata.

Action Director:
Validates the selected action and plays the correct animation montage or slot-based gesture.

Presence Layer:
Designed for idle presence such as breathing, glances, thinking pauses, weight shifts, and subtle body behavior.

## Key Features

- Unreal Engine 5 project
- MetaHuman-compatible embodied AI design
- Real-time AI conversation flow
- Bubble / typewriter-style reply display
- Context-aware gesture selection
- Animation action library using DataAssets
- Cooldowns and recent-action memory to reduce gesture spam
- Modular C++ components for AI client, conversation flow, signals, and action direction
- Backend proxy approach so AI keys are not stored in the Unreal client

## Main Components

- CompanionAIClientComponent
- CompanionConvFlowComponent
- ConvBodyDirectorComponent
- GoldenActionDirectorComponent
- RealtimeSignalsComponent
- CompanionAIIntentTypes
- CompanionActionLibrary

## Animation Architecture

The animation system is designed to scale beyond a few hardcoded gestures.

Instead of sending every animation to the AI, actions can be grouped by meaning such as Greeting, Thinking, CalmTalk, ExcitedTalk, Praise, Comfort, Confused, Shy, Listening, CelebrateSmall, CelebrateBig, and IdlePresence.

Each action can carry metadata such as tag, group, description, use cases, avoid cases, energy level, cooldown, body mode, and locomotion compatibility.

This allows the system to shortlist valid actions first, then choose the best gesture from a smaller context-aware set.

## Running Locally

Clone the repository:

git clone https://github.com/12ziyad/companionai.git
cd companionai

Open the Unreal project:

companionai.uproject

If Unreal asks to rebuild C++ modules, click Yes.

If needed, right click companionai.uproject, generate Visual Studio project files, open the generated solution, and build the project.

## AI Backend Setup

Companion AI sends user input to a backend /chat endpoint.

The Unreal client expects the backend to accept a text message and return a replyText field.

Example request:

{ "text": "hello" }

Example response:

{ "replyText": "Hey, I am here." }

Configure ChatEndpoint inside the project to point to your own backend route.

Production AI keys are not included in this repository. AI provider keys should stay server-side behind a secure backend proxy, not inside the Unreal client.

## Asset Notes

Some MetaHuman, character, animation, or marketplace assets may need to be installed or configured separately depending on licensing and local Unreal setup.

This repository focuses on the Companion AI source architecture, C++ components, project configuration, and behavior pipeline.

## Security

Production AI keys and private backend credentials are not included.

Do not hardcode OpenAI, Groq, OpenRouter, or other model API keys inside Unreal client code. Use a backend proxy for model access.

## Status

Companion AI is an active embodied AI build focused on real-time conversation, contextual body language, animation planning, and digital presence.
