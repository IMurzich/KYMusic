#include "AppController.h"

void AppController::ensureMyWaveLoaded() {
  m_personalController->ensureMyWaveLoaded();
}

void AppController::refreshMyWave() {
  m_personalController->refreshMyWave();
}

void AppController::loadMoreMyWave() {
  m_personalController->loadMoreMyWave();
}

void AppController::loadRecommendations() {
  m_personalController->loadRecommendations();
}

void AppController::loadWheel() {
  m_personalController->loadWheel();
}
