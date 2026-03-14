#pragma once

#include "ofMain.h"

class ofApp : public ofBaseApp{

	public:
		void setup() override;
		void update() override;
		void draw() override;
		void exit() override;

		void keyPressed(int key) override;
		void keyReleased(int key) override;
		void mouseMoved(int x, int y ) override;
		void mouseDragged(int x, int y, int button) override;
		void mousePressed(int x, int y, int button) override;
		void mouseReleased(int x, int y, int button) override;
		void mouseScrolled(int x, int y, float scrollX, float scrollY) override;
		void mouseEntered(int x, int y) override;
		void mouseExited(int x, int y) override;
		void windowResized(int w, int h) override;
		void dragEvent(ofDragInfo dragInfo) override;
		void gotMessage(ofMessage msg) override;

	private:
		struct Droplet {
			ofVec2f pos;
			ofVec2f prevPos;
			ofColor color = ofColor(180, 215, 255);
			float verticalVelocity = 0.0f;
			float radius = 2.0f;
			float alpha = 180.0f;
			float age = 0.0f;
			float maxAge = 12.0f;
			bool alive = true;
		};

		struct SimulationConfig {
			float spawnRate = 140.0f;
			float dropletBaseSpeed = 180.0f;
			float speedVariation = 0.35f;
			float dropletRadius = 1.8f;
			float dropletAlpha = 180.0f;
			float maxDropletAge = 12.0f;
			int maxDroplets = 4500;

			float entryCenterY = 0.5f;
			float entrySpread = 0.4f;

			float pathProbeAhead = 10.0f;
			float pathProbeStep = 6.0f;
			float pathAttraction = 1.0f;
			float branchChance = 0.12f;
			float verticalJitter = 32.0f;

			float influenceDeposit = 1.2f;
			float influenceRadius = 10.0f;
			float influenceDecay = 0.16f;
		};

		void resizeInfluenceField(int width, int height);
		void resetSimulation();
		void spawnDroplet();
		void updateDroplet(Droplet& droplet, float dt);
		void depositInfluence(const ofVec2f& position, float amount, const ofColor& color);
		float sampleInfluenceAt(float x, float y) const;
		float sampleInfluenceCell(int gx, int gy) const;
		ofFloatColor sampleTrailColorAt(float x, float y) const;
		ofFloatColor sampleTrailColorCell(int gx, int gy) const;
		ofColor randomBlueColor() const;
		ofColor colorFromTrailAt(float x, float y) const;
		SimulationConfig captureCurrentConfig() const;
		void applyConfig(const SimulationConfig& config);
		void saveCurrentConfig();
		void loadSavedConfigs();
		void persistSavedConfigs() const;
		void activateConfigIndex(int index, bool shouldResetSimulation);
		void advanceAutoPlay(float dt);
		ofJson configToJson(const SimulationConfig& config) const;
		bool configFromJson(const ofJson& item, SimulationConfig& config) const;
		void recomputeDebugStats();
		void sanitizeTrailFields();

		std::vector<Droplet> droplets;
		std::vector<float> influenceField;
		std::vector<ofFloatColor> trailColorField;
		std::vector<float> trailColorWeightField;

		int fieldCols = 0;
		int fieldRows = 0;
		float fieldCellSize = 8.0f;
		float spawnAccumulator = 0.0f;
		bool paused = false;
		bool showHud = true;

		float spawnRate = 140.0f;
		float dropletBaseSpeed = 180.0f;
		float speedVariation = 0.35f;
		float dropletRadius = 1.8f;
		float dropletAlpha = 180.0f;
		float maxDropletAge = 12.0f;
		int maxDroplets = 4500;

		float entryCenterY = 0.5f;
		float entrySpread = 0.4f;

		float pathProbeAhead = 10.0f;
		float pathProbeStep = 6.0f;
		float pathAttraction = 1.0f;
		float branchChance = 0.12f;
		float verticalJitter = 32.0f;

		float influenceDeposit = 1.2f;
		float influenceRadius = 10.0f;
		float influenceDecay = 0.16f;
		float influenceRenderGain = 20.0f;
		float influenceThreshold = 0.04f;

		std::vector<SimulationConfig> savedConfigs;
		int activeConfigIndex = -1;
		bool autoPlaySavedConfigs = false;
		float autoPlaySecondsPerConfig = 30.0f;
		float autoPlayElapsed = 0.0f;
		std::string configFolderPath;

		float baseHue = 145.0f;
		float baseSaturation = 165.0f;
		float baseBrightness = 245.0f;

		bool showDebugStats = false;
		int debugNanCells = 0;
		int debugDarkCells = 0;
		int debugValidColorCells = 0;
		float debugAvgLuma = 0.0f;
		float debugMinLuma = 1.0f;
		float debugMaxLuma = 0.0f;
};
