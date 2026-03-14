#include "ofApp.h"

#include <algorithm>
#include <cmath>
#include <fstream>


namespace {
constexpr float kSpawnMargin = 10.0f;
constexpr float kPathClampPadding = 4.0f;

float colorLuma(const ofFloatColor& color){
	return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

ofColor enforceMinLuma(const ofColor& color, float minLuma){
	ofFloatColor normalized(
		ofClamp(static_cast<float>(color.r) / 255.0f, 0.0f, 1.0f),
		ofClamp(static_cast<float>(color.g) / 255.0f, 0.0f, 1.0f),
		ofClamp(static_cast<float>(color.b) / 255.0f, 0.0f, 1.0f),
		1.0f
	);

	float luma = colorLuma(normalized);
	if(luma >= minLuma || luma <= 0.00001f){
		return color;
	}

	float gain = minLuma / luma;
	normalized.r = ofClamp(normalized.r * gain, 0.0f, 1.0f);
	normalized.g = ofClamp(normalized.g * gain, 0.0f, 1.0f);
	normalized.b = ofClamp(normalized.b * gain, 0.0f, 1.0f);

	return ofColor(
		static_cast<unsigned char>(normalized.r * 255.0f),
		static_cast<unsigned char>(normalized.g * 255.0f),
		static_cast<unsigned char>(normalized.b * 255.0f),
		255
	);
}

ofFloatColor enforceMinLuma(const ofFloatColor& color, float minLuma){
	ofColor converted(
		static_cast<unsigned char>(ofClamp(color.r, 0.0f, 1.0f) * 255.0f),
		static_cast<unsigned char>(ofClamp(color.g, 0.0f, 1.0f) * 255.0f),
		static_cast<unsigned char>(ofClamp(color.b, 0.0f, 1.0f) * 255.0f),
		255
	);

	ofColor adjusted = enforceMinLuma(converted, minLuma);
	return ofFloatColor(
		adjusted.r / 255.0f,
		adjusted.g / 255.0f,
		adjusted.b / 255.0f,
		1.0f
	);
}

}

//--------------------------------------------------------------
void ofApp::setup(){
	ofSetFrameRate(60);
	ofSetVerticalSync(true);
	ofSetBackgroundColor(ofColor::white);

	configFolderPath = ofToDataPath("configs", true);
	resizeInfluenceField(ofGetWidth(), ofGetHeight());
	loadSavedConfigs();
	resetSimulation();
}

//--------------------------------------------------------------
void ofApp::update(){
	float dt = ofGetLastFrameTime();
	dt = ofClamp(dt, 1.0f / 240.0f, 1.0f / 20.0f);

	advanceAutoPlay(dt);

	if(paused){
		return;
	}

	float decayFactor = std::max(0.0f, 1.0f - influenceDecay * dt);
	for(size_t i = 0; i < influenceField.size(); ++i){
		influenceField[i] *= decayFactor;
		// REMOVE OR COMMENT OUT THESE TWO LINES:
		// trailColorField[i] *= decayFactor; 
		// trailColorWeightField[i] *= decayFactor;
	}

	spawnAccumulator += spawnRate * dt;
	while(spawnAccumulator >= 1.0f && static_cast<int>(droplets.size()) < maxDroplets){
		spawnAccumulator -= 1.0f;
		spawnDroplet();
	}

	for(Droplet& droplet : droplets){
		if(droplet.alive){
			updateDroplet(droplet, dt);
		}
	}

	droplets.erase(
		std::remove_if(droplets.begin(), droplets.end(), [](const Droplet& droplet){ return !droplet.alive; }),
		droplets.end()
	);

	recomputeDebugStats();

}

//--------------------------------------------------------------
void ofApp::draw(){
	ofBackground(8, 10, 14);

	ofPushStyle();
	for(int y = 0; y < fieldRows; ++y){
		for(int x = 0; x < fieldCols; ++x){
			float intensity = sampleInfluenceCell(x, y);
			if(intensity < influenceThreshold){
				continue;
			}

			float alpha = ofClamp(intensity * influenceRenderGain, 0.0f, 95.0f);
			ofFloatColor cellColor = sampleTrailColorCell(x, y);
			ofColor drawColor(
				static_cast<unsigned char>(ofClamp(cellColor.r, 0.0f, 1.0f) * 255.0f),
				static_cast<unsigned char>(ofClamp(cellColor.g, 0.0f, 1.0f) * 255.0f),
				static_cast<unsigned char>(ofClamp(cellColor.b, 0.0f, 1.0f) * 255.0f),
				255
			);
			drawColor.a = static_cast<unsigned char>(alpha);
			ofSetColor(drawColor);
			ofDrawRectangle(x * fieldCellSize, y * fieldCellSize, fieldCellSize, fieldCellSize);
		}
	}
	ofPopStyle();

	ofPushStyle();
	for(const Droplet& droplet : droplets){
		float ageRatio = droplet.maxAge > 0.0f ? (droplet.age / droplet.maxAge) : 1.0f;
		float fade = 1.0f - ofClamp(ageRatio, 0.0f, 1.0f);
		ofSetColor(droplet.color, droplet.alpha * fade);
		ofDrawLine(droplet.prevPos, droplet.pos);
		ofColor headColor = droplet.color;
		headColor.r = std::min(255, headColor.r + 26);
		headColor.g = std::min(255, headColor.g + 26);
		headColor.b = std::min(255, headColor.b + 26);
		ofSetColor(headColor, std::min(255.0f, droplet.alpha * fade + 25.0f));
		ofDrawCircle(droplet.pos, droplet.radius);
	}
	ofPopStyle();

	if(showHud){
		ofPushStyle();
		ofSetColor(0, 0, 0, 160);
		ofDrawRectangle(12, 12, 450, 250);
		ofSetColor(230);

		std::string hud;
		hud += "Rain Droplet Path Field\n";
		hud += "Droplets: " + ofToString(droplets.size()) + " / " + ofToString(maxDroplets) + "\n";
		hud += "FPS: " + ofToString(ofGetFrameRate(), 1) + "\n\n";
		hud += "Spawn rate [Q/q]: " + ofToString(spawnRate, 1) + " / sec\n";
		hud += "Speed [W/w]: " + ofToString(dropletBaseSpeed, 1) + " px/s\n";
		hud += "Attraction [E/e]: " + ofToString(pathAttraction, 2) + "\n";
		hud += "Branch chance [T/t]: " + ofToString(branchChance, 2) + "\n";
		hud += "Jitter [J/j]: " + ofToString(verticalJitter, 1) + "\n";
		hud += "Field decay [U/u]: " + ofToString(influenceDecay, 2) + "\n";
		hud += "Deposit [I/i]: " + ofToString(influenceDeposit, 2) + "\n";
		hud += "Radius [O/o]: " + ofToString(influenceRadius, 1) + "\n";
		hud += "Entry spread [S/s]: " + ofToString(entrySpread, 2) + "\n";
		hud += "Entry center Y [arrow up/down]: " + ofToString(entryCenterY, 2) + "\n";
		hud += "Base hue [H/h]: " + ofToString(baseHue, 0) + "\n";
		hud += "Base sat [S/s]: " + ofToString(baseSaturation, 0) + "\n";
		hud += "Base val [V/v]: " + ofToString(baseBrightness, 0) + "\n";
		hud += "Saved presets: " + ofToString(savedConfigs.size());
		if(activeConfigIndex >= 0 && activeConfigIndex < static_cast<int>(savedConfigs.size())){
			hud += " (active: " + ofToString(activeConfigIndex + 1) + ")";
		}
		hud += "\n";
		hud += "Autoplay [M]: " + std::string(autoPlaySavedConfigs ? "ON" : "OFF");
		if(autoPlaySavedConfigs){
			hud += "  next in " + ofToString(std::max(0.0f, autoPlaySecondsPerConfig - autoPlayElapsed), 1) + "s";
		}
		hud += "\n";
		hud += "Save preset [P], Prev [[], Next []], Jump [1-9], Clear presets [C]\n";
		hud += "Pause [SPACE], Reset [R], HUD [F1], Debug [F2], Sanitize [F3]";

		if(showDebugStats){
			hud += "\n\n[Debug Trail Stats]\n";
			hud += "Valid color cells: " + ofToString(debugValidColorCells) + "\n";
			hud += "Dark cells: " + ofToString(debugDarkCells) + "\n";
			hud += "NaN/Inf cells: " + ofToString(debugNanCells) + "\n";
			hud += "Luma avg/min/max: " + ofToString(debugAvgLuma, 3) + " / " + ofToString(debugMinLuma, 3) + " / " + ofToString(debugMaxLuma, 3);
		}

		ofDrawBitmapStringHighlight(hud, 20, 34, ofColor(0, 0, 0, 0), ofColor(235));
		ofPopStyle();
	}

}

//--------------------------------------------------------------
void ofApp::exit(){

}

//--------------------------------------------------------------
void ofApp::keyPressed(int key){
	switch(key){
		case ' ':
			paused = !paused;
			break;
		case 'r':
		case 'R':
			resetSimulation();
			break;
		case OF_KEY_F1:
			showHud = !showHud;
			break;
		case OF_KEY_F2:
			showDebugStats = !showDebugStats;
			break;
		case OF_KEY_F3:
			sanitizeTrailFields();
			recomputeDebugStats();
			break;
		case 'p':
		case 'P':
			saveCurrentConfig();
			break;
		case 'm':
		case 'M':
			autoPlaySavedConfigs = !autoPlaySavedConfigs;
			autoPlayElapsed = 0.0f;
			if(autoPlaySavedConfigs && !savedConfigs.empty() && activeConfigIndex < 0){
				activateConfigIndex(0, true);
			}
			break;
		case '[':
			if(!savedConfigs.empty()){
				int index = activeConfigIndex <= 0 ? static_cast<int>(savedConfigs.size()) - 1 : activeConfigIndex - 1;
				activateConfigIndex(index, true);
				autoPlayElapsed = 0.0f;
			}
			break;
		case ']':
			if(!savedConfigs.empty()){
				int index = (activeConfigIndex + 1) % static_cast<int>(savedConfigs.size());
				activateConfigIndex(index, true);
				autoPlayElapsed = 0.0f;
			}
			break;
		case 'c':
		case 'C':
			savedConfigs.clear();
			activeConfigIndex = -1;
			autoPlaySavedConfigs = false;
			autoPlayElapsed = 0.0f;
			persistSavedConfigs();
			break;
		case 'Q':
			spawnRate = std::min(1000.0f, spawnRate + 10.0f);
			break;
		case 'q':
			spawnRate = std::max(0.0f, spawnRate - 10.0f);
			break;
		case 'W':
			dropletBaseSpeed = std::min(800.0f, dropletBaseSpeed + 10.0f);
			break;
		case 'w':
			dropletBaseSpeed = std::max(10.0f, dropletBaseSpeed - 10.0f);
			break;
		case 'E':
			pathAttraction = std::min(5.0f, pathAttraction + 0.05f);
			break;
		case 'e':
			pathAttraction = std::max(0.0f, pathAttraction - 0.05f);
			break;
		case 'T':
			branchChance = std::min(1.0f, branchChance + 0.01f);
			break;
		case 't':
			branchChance = std::max(0.0f, branchChance - 0.01f);
			break;
		case 'J':
			verticalJitter = std::min(240.0f, verticalJitter + 2.0f);
			break;
		case 'j':
			verticalJitter = std::max(0.0f, verticalJitter - 2.0f);
			break;
		case 'U':
			influenceDecay = std::min(4.0f, influenceDecay + 0.02f);
			break;
		case 'u':
			influenceDecay = std::max(0.0f, influenceDecay - 0.02f);
			break;
		case 'I':
			influenceDeposit = std::min(8.0f, influenceDeposit + 0.05f);
			break;
		case 'i':
			influenceDeposit = std::max(0.02f, influenceDeposit - 0.05f);
			break;
		case 'O':
			influenceRadius = std::min(50.0f, influenceRadius + 0.5f);
			break;
		case 'o':
			influenceRadius = std::max(1.0f, influenceRadius - 0.5f);
			break;
		case 'Z':
			entrySpread = std::min(1.0f, entrySpread + 0.02f);
			break;
		case 'z':
			entrySpread = std::max(0.0f, entrySpread - 0.02f);
			break;
		case OF_KEY_UP:
			entryCenterY = std::max(0.0f, entryCenterY - 0.02f);
			break;
		case OF_KEY_DOWN:
			entryCenterY = std::min(1.0f, entryCenterY + 0.02f);
			break;
		case 'H':
			baseHue = std::fmod(baseHue + 4.0f, 255.0f);
			break;
		case 'h':
			baseHue = std::fmod(baseHue - 4.0f + 255.0f, 255.0f);
			break;
		case 'S':
			baseSaturation = std::min(255.0f, baseSaturation + 4.0f);
			break;
		case 's':
			baseSaturation = std::max(0.0f, baseSaturation - 4.0f);
			break;
		case 'V':
			baseBrightness = std::min(255.0f, baseBrightness + 4.0f);
			break;
		case 'v':
			baseBrightness = std::max(0.0f, baseBrightness - 4.0f);
			break;
		default:
			if(key >= '1' && key <= '9'){
				int targetIndex = key - '1';
				if(targetIndex < static_cast<int>(savedConfigs.size())){
					activateConfigIndex(targetIndex, true);
				}
			}
			break;
	}

}

//--------------------------------------------------------------
void ofApp::keyReleased(int key){

}

//--------------------------------------------------------------
void ofApp::mouseMoved(int x, int y ){

}

//--------------------------------------------------------------
void ofApp::mouseDragged(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mousePressed(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mouseReleased(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mouseScrolled(int x, int y, float scrollX, float scrollY){

}

//--------------------------------------------------------------
void ofApp::mouseEntered(int x, int y){

}

//--------------------------------------------------------------
void ofApp::mouseExited(int x, int y){

}

//--------------------------------------------------------------
void ofApp::windowResized(int w, int h){
	resizeInfluenceField(w, h);
}

//--------------------------------------------------------------
void ofApp::gotMessage(ofMessage msg){

}

//--------------------------------------------------------------
void ofApp::dragEvent(ofDragInfo dragInfo){ 

}

//--------------------------------------------------------------
void ofApp::resizeInfluenceField(int width, int height){
	fieldCols = std::max(1, static_cast<int>(std::ceil(width / fieldCellSize)));
	fieldRows = std::max(1, static_cast<int>(std::ceil(height / fieldCellSize)));
	influenceField.assign(static_cast<size_t>(fieldCols * fieldRows), 0.0f);
	trailColorField.assign(static_cast<size_t>(fieldCols * fieldRows), ofFloatColor(0.0f, 0.0f, 0.0f, 1.0f));
	trailColorWeightField.assign(static_cast<size_t>(fieldCols * fieldRows), 0.0f);
}

//--------------------------------------------------------------
void ofApp::resetSimulation(){
	droplets.clear();
	spawnAccumulator = 0.0f;
	std::fill(influenceField.begin(), influenceField.end(), 0.0f);
	std::fill(trailColorField.begin(), trailColorField.end(), ofFloatColor(0.0f, 0.0f, 0.0f, 1.0f));
	std::fill(trailColorWeightField.begin(), trailColorWeightField.end(), 0.0f);
}

//--------------------------------------------------------------
void ofApp::spawnDroplet(){
	Droplet droplet;
	droplet.pos.x = ofGetWidth() + ofRandom(0.0f, kSpawnMargin);

	float center = entryCenterY * ofGetHeight();
	float halfRange = entrySpread * ofGetHeight() * 0.5f;
	droplet.pos.y = ofClamp(center + ofRandom(-halfRange, halfRange), 0.0f, static_cast<float>(ofGetHeight()));

	droplet.prevPos = droplet.pos;
	droplet.verticalVelocity = ofRandom(-verticalJitter, verticalJitter) * 0.2f;
	droplet.radius = std::max(0.4f, dropletRadius + ofRandom(-0.7f, 0.9f));
	droplet.alpha = ofClamp(dropletAlpha + ofRandom(-40.0f, 25.0f), 40.0f, 255.0f);
	droplet.maxAge = std::max(1.0f, maxDropletAge + ofRandom(-2.5f, 3.0f));
	droplet.color = colorFromTrailAt(droplet.pos.x - pathProbeAhead, droplet.pos.y);

	droplets.push_back(droplet);
}

//--------------------------------------------------------------
void ofApp::updateDroplet(Droplet& droplet, float dt){
	droplet.prevPos = droplet.pos;
	droplet.age += dt;

	float randomSpeed = 1.0f + ofRandom(-speedVariation, speedVariation);
	float speed = std::max(10.0f, dropletBaseSpeed * randomSpeed);

	float candidateCenter = sampleInfluenceAt(droplet.pos.x - pathProbeAhead, droplet.pos.y);
	float candidateUp = sampleInfluenceAt(droplet.pos.x - pathProbeAhead, droplet.pos.y - pathProbeStep);
	float candidateDown = sampleInfluenceAt(droplet.pos.x - pathProbeAhead, droplet.pos.y + pathProbeStep);

	float targetOffset = 0.0f;
	if(ofRandomuf() < branchChance){
		targetOffset = ofRandom(-pathProbeStep, pathProbeStep);
	}else{
		float best = candidateCenter;
		targetOffset = 0.0f;
		if(candidateUp > best){
			best = candidateUp;
			targetOffset = -pathProbeStep;
		}
		if(candidateDown > best){
			targetOffset = pathProbeStep;
		}
	}

	float influenceBias = pathAttraction * targetOffset * 12.0f;
	float randomVertical = ofRandom(-verticalJitter, verticalJitter);
	droplet.verticalVelocity = ofLerp(droplet.verticalVelocity, influenceBias + randomVertical, 0.12f);

	droplet.pos.x -= speed * dt;
	droplet.pos.y += droplet.verticalVelocity * dt;
	droplet.pos.y = ofClamp(droplet.pos.y, kPathClampPadding, static_cast<float>(ofGetHeight()) - kPathClampPadding);

	depositInfluence(droplet.pos, influenceDeposit * dt * 60.0f, droplet.color);

	if(droplet.pos.x < -kSpawnMargin || droplet.age >= droplet.maxAge){
		droplet.alive = false;
	}
}

//--------------------------------------------------------------
void ofApp::depositInfluence(const ofVec2f& position, float amount, const ofColor& color){
    float radiusInCells = std::max(1.0f, influenceRadius / fieldCellSize);
    int centerX = static_cast<int>(position.x / fieldCellSize);
    int centerY = static_cast<int>(position.y / fieldCellSize);
    int reach = static_cast<int>(std::ceil(radiusInCells));
    
    ofFloatColor normalizedColor(
        ofClamp(static_cast<float>(color.r) / 255.0f, 0.0f, 1.0f),
        ofClamp(static_cast<float>(color.g) / 255.0f, 0.0f, 1.0f),
        ofClamp(static_cast<float>(color.b) / 255.0f, 0.0f, 1.0f),
        1.0f
    );

    for(int oy = -reach; oy <= reach; ++oy){
        for(int ox = -reach; ox <= reach; ++ox){
            int x = centerX + ox;
            int y = centerY + oy;
            if(x < 0 || x >= fieldCols || y < 0 || y >= fieldRows) continue;

            float distance = std::sqrt(static_cast<float>(ox * ox + oy * oy));
            if(distance > radiusInCells) continue;

            float falloff = 1.0f - (distance / radiusInCells);
            size_t index = static_cast<size_t>(y * fieldCols + x);
            float cellWeight = amount * falloff;

            // 1. Keep the influence (intensity/alpha) additive so it still glows/builds up
            influenceField[index] += cellWeight;

            // 2. CHANGE: Use Lerp for the color. 
            // The '0.15f' is the "color stickiness". 
            // Higher = trail changes color instantly. Lower = trail changes color slowly.
            float blendRate = ofClamp(cellWeight * 0.15f, 0.0f, 1.0f);
            trailColorField[index].lerp(normalizedColor, blendRate);
            
            // Note: We no longer need trailColorWeightField for the color calculation 
            // if we use this method, but keep it if other parts of your code rely on it.
        }
    }
}

//--------------------------------------------------------------
float ofApp::sampleInfluenceAt(float x, float y) const{
	int gx = static_cast<int>(x / fieldCellSize);
	int gy = static_cast<int>(y / fieldCellSize);
	return sampleInfluenceCell(gx, gy);
}

//--------------------------------------------------------------
float ofApp::sampleInfluenceCell(int gx, int gy) const{
	if(gx < 0 || gx >= fieldCols || gy < 0 || gy >= fieldRows){
		return 0.0f;
	}

	int idx = gy * fieldCols + gx;
	return influenceField[static_cast<size_t>(idx)];
}

//--------------------------------------------------------------
ofFloatColor ofApp::sampleTrailColorAt(float x, float y) const{
	int gx = static_cast<int>(x / fieldCellSize);
	int gy = static_cast<int>(y / fieldCellSize);
	return sampleTrailColorCell(gx, gy);
}

//--------------------------------------------------------------
ofFloatColor ofApp::sampleTrailColorCell(int gx, int gy) const{
    if(gx < 0 || gx >= fieldCols || gy < 0 || gy >= fieldRows){
        return ofFloatColor(0.1f, 0.45f, 0.9f, 1.0f);
    }

    size_t idx = static_cast<size_t>(gy * fieldCols + gx);
    ofFloatColor current = trailColorField[idx];

    // Ensure it's not too dark (using your existing luma logic)
    float luma = colorLuma(current);
    if(luma < 0.12f){
        return enforceMinLuma(current, 0.12f);
    }
    return current;
}

//--------------------------------------------------------------
ofColor ofApp::randomBlueColor() const{
	ofColor color;
	float hueJitter = ofRandom(-12.0f, 12.0f);
	float saturationJitter = ofRandom(-18.0f, 18.0f);
	float brightnessJitter = ofRandom(-14.0f, 10.0f);
	float hue = std::fmod(baseHue + hueJitter + 255.0f, 255.0f);
	float saturation = ofClamp(baseSaturation + saturationJitter, 0.0f, 255.0f);
	float brightness = ofClamp(baseBrightness + brightnessJitter, 110.0f, 255.0f);
	color.setHsb(static_cast<unsigned char>(hue), static_cast<unsigned char>(saturation), static_cast<unsigned char>(brightness));
	return enforceMinLuma(color, 0.32f);
}

//--------------------------------------------------------------
ofColor ofApp::colorFromTrailAt(float x, float y) const{
	float influence = sampleInfluenceAt(x, y);
	if(influence < influenceThreshold){
		return randomBlueColor();
	}

	ofFloatColor base = sampleTrailColorAt(x, y);
	ofColor baseColor(
		static_cast<unsigned char>(ofClamp(base.r, 0.0f, 1.0f) * 255.0f),
		static_cast<unsigned char>(ofClamp(base.g, 0.0f, 1.0f) * 255.0f),
		static_cast<unsigned char>(ofClamp(base.b, 0.0f, 1.0f) * 255.0f),
		255
	);
	ofColor randomBlue = randomBlueColor();
	float baseLuma = colorLuma(base);
	if(baseLuma < 0.08f){
		return randomBlue;
	}

	float mix = ofMap(baseLuma, 0.08f, 0.40f, 0.80f, 0.28f, true);
	ofColor mixed;
	mixed.r = static_cast<unsigned char>(ofLerp(baseColor.r, randomBlue.r, mix));
	mixed.g = static_cast<unsigned char>(ofLerp(baseColor.g, randomBlue.g, mix));
	mixed.b = static_cast<unsigned char>(ofLerp(baseColor.b, randomBlue.b, mix));
	mixed.a = 255;
	return enforceMinLuma(mixed, 0.26f);
}

//--------------------------------------------------------------
ofApp::SimulationConfig ofApp::captureCurrentConfig() const{
	SimulationConfig config;
	config.spawnRate = spawnRate;
	config.dropletBaseSpeed = dropletBaseSpeed;
	config.speedVariation = speedVariation;
	config.dropletRadius = dropletRadius;
	config.dropletAlpha = dropletAlpha;
	config.maxDropletAge = maxDropletAge;
	config.maxDroplets = maxDroplets;
	config.entryCenterY = entryCenterY;
	config.entrySpread = entrySpread;
	config.pathProbeAhead = pathProbeAhead;
	config.pathProbeStep = pathProbeStep;
	config.pathAttraction = pathAttraction;
	config.branchChance = branchChance;
	config.verticalJitter = verticalJitter;
	config.influenceDeposit = influenceDeposit;
	config.influenceRadius = influenceRadius;
	config.influenceDecay = influenceDecay;
	return config;
}

//--------------------------------------------------------------
void ofApp::applyConfig(const SimulationConfig& config){
	spawnRate = config.spawnRate;
	dropletBaseSpeed = config.dropletBaseSpeed;
	speedVariation = config.speedVariation;
	dropletRadius = config.dropletRadius;
	dropletAlpha = config.dropletAlpha;
	maxDropletAge = config.maxDropletAge;
	maxDroplets = std::max(1, config.maxDroplets);
	entryCenterY = ofClamp(config.entryCenterY, 0.0f, 1.0f);
	entrySpread = ofClamp(config.entrySpread, 0.0f, 1.0f);
	pathProbeAhead = std::max(0.0f, config.pathProbeAhead);
	pathProbeStep = std::max(0.2f, config.pathProbeStep);
	pathAttraction = std::max(0.0f, config.pathAttraction);
	branchChance = ofClamp(config.branchChance, 0.0f, 1.0f);
	verticalJitter = std::max(0.0f, config.verticalJitter);
	influenceDeposit = std::max(0.01f, config.influenceDeposit);
	influenceRadius = std::max(1.0f, config.influenceRadius);
	influenceDecay = std::max(0.0f, config.influenceDecay);
}

//--------------------------------------------------------------
void ofApp::saveCurrentConfig(){
	savedConfigs.push_back(captureCurrentConfig());
	activeConfigIndex = static_cast<int>(savedConfigs.size()) - 1;
	persistSavedConfigs();
}

//--------------------------------------------------------------
void ofApp::loadSavedConfigs(){
	savedConfigs.clear();
	activeConfigIndex = -1;
	ofDirectory configDir(configFolderPath);
	if(!configDir.exists()){
		configDir.create(true);
	}

	configDir.allowExt("json");
	configDir.listDir();

	for(size_t i = 0; i < configDir.size(); ++i){
		std::ifstream input(configDir.getPath(i));
		if(!input.is_open()){
			continue;
		}

		ofJson item;
		try{
			input >> item;
		}catch(...){
			continue;
		}

		SimulationConfig config;
		if(configFromJson(item, config)){
			savedConfigs.push_back(config);
		}
	}

	if(!savedConfigs.empty()){
		activeConfigIndex = 0;
		applyConfig(savedConfigs[0]);
	}
}

//--------------------------------------------------------------
void ofApp::persistSavedConfigs() const{
	ofDirectory configDir(configFolderPath);
	if(!configDir.exists()){
		configDir.create(true);
	}

	configDir.allowExt("json");
	configDir.listDir();
	for(size_t i = 0; i < configDir.size(); ++i){
		ofFile::removeFile(configDir.getPath(i), false);
	}

	for(size_t i = 0; i < savedConfigs.size(); ++i){
		std::string fileName = "config_" + ofToString(i + 1) + ".json";
		std::string filePath = ofFilePath::join(configFolderPath, fileName);
		std::ofstream output(filePath);
		if(output.is_open()){
			output << configToJson(savedConfigs[i]).dump(2);
		}
	}
}

//--------------------------------------------------------------
ofJson ofApp::configToJson(const SimulationConfig& config) const{
	ofJson item;
	item["spawnRate"] = config.spawnRate;
	item["dropletBaseSpeed"] = config.dropletBaseSpeed;
	item["speedVariation"] = config.speedVariation;
	item["dropletRadius"] = config.dropletRadius;
	item["dropletAlpha"] = config.dropletAlpha;
	item["maxDropletAge"] = config.maxDropletAge;
	item["maxDroplets"] = config.maxDroplets;
	item["entryCenterY"] = config.entryCenterY;
	item["entrySpread"] = config.entrySpread;
	item["pathProbeAhead"] = config.pathProbeAhead;
	item["pathProbeStep"] = config.pathProbeStep;
	item["pathAttraction"] = config.pathAttraction;
	item["branchChance"] = config.branchChance;
	item["verticalJitter"] = config.verticalJitter;
	item["influenceDeposit"] = config.influenceDeposit;
	item["influenceRadius"] = config.influenceRadius;
	item["influenceDecay"] = config.influenceDecay;
	return item;
}

//--------------------------------------------------------------
bool ofApp::configFromJson(const ofJson& item, SimulationConfig& config) const{
	if(!item.is_object()){
		return false;
	}

	SimulationConfig parsed = captureCurrentConfig();
	parsed.spawnRate = item.value("spawnRate", parsed.spawnRate);
	parsed.dropletBaseSpeed = item.value("dropletBaseSpeed", parsed.dropletBaseSpeed);
	parsed.speedVariation = item.value("speedVariation", parsed.speedVariation);
	parsed.dropletRadius = item.value("dropletRadius", parsed.dropletRadius);
	parsed.dropletAlpha = item.value("dropletAlpha", parsed.dropletAlpha);
	parsed.maxDropletAge = item.value("maxDropletAge", parsed.maxDropletAge);
	parsed.maxDroplets = item.value("maxDroplets", parsed.maxDroplets);
	parsed.entryCenterY = item.value("entryCenterY", parsed.entryCenterY);
	parsed.entrySpread = item.value("entrySpread", parsed.entrySpread);
	parsed.pathProbeAhead = item.value("pathProbeAhead", parsed.pathProbeAhead);
	parsed.pathProbeStep = item.value("pathProbeStep", parsed.pathProbeStep);
	parsed.pathAttraction = item.value("pathAttraction", parsed.pathAttraction);
	parsed.branchChance = item.value("branchChance", parsed.branchChance);
	parsed.verticalJitter = item.value("verticalJitter", parsed.verticalJitter);
	parsed.influenceDeposit = item.value("influenceDeposit", parsed.influenceDeposit);
	parsed.influenceRadius = item.value("influenceRadius", parsed.influenceRadius);
	parsed.influenceDecay = item.value("influenceDecay", parsed.influenceDecay);

	config = parsed;
	return true;
}

//--------------------------------------------------------------
void ofApp::activateConfigIndex(int index, bool shouldResetSimulation){
	if(index < 0 || index >= static_cast<int>(savedConfigs.size())){
		return;
	}

	activeConfigIndex = index;
	applyConfig(savedConfigs[static_cast<size_t>(index)]);
	autoPlayElapsed = 0.0f;
	if(shouldResetSimulation){
		resetSimulation();
	}
}

//--------------------------------------------------------------
void ofApp::advanceAutoPlay(float dt){
	if(!autoPlaySavedConfigs || savedConfigs.empty()){
		return;
	}

	autoPlayElapsed += dt;
	if(autoPlayElapsed < autoPlaySecondsPerConfig){
		return;
	}

	int nextIndex = activeConfigIndex < 0 ? 0 : (activeConfigIndex + 1) % static_cast<int>(savedConfigs.size());
	activateConfigIndex(nextIndex, true);
}

//--------------------------------------------------------------
void ofApp::recomputeDebugStats(){
	debugNanCells = 0;
	debugDarkCells = 0;
	debugValidColorCells = 0;
	debugAvgLuma = 0.0f;
	debugMinLuma = 1.0f;
	debugMaxLuma = 0.0f;

	for(size_t i = 0; i < trailColorWeightField.size(); ++i){
		float weight = trailColorWeightField[i];
		const ofFloatColor& summed = trailColorField[i];

		if(!std::isfinite(weight) || !std::isfinite(summed.r) || !std::isfinite(summed.g) || !std::isfinite(summed.b)){
			debugNanCells++;
			continue;
		}

		if(weight <= 0.0001f){
			continue;
		}

		ofFloatColor normalized = summed / weight;
		if(!std::isfinite(normalized.r) || !std::isfinite(normalized.g) || !std::isfinite(normalized.b)){
			debugNanCells++;
			continue;
		}

		float luma = 0.2126f * normalized.r + 0.7152f * normalized.g + 0.0722f * normalized.b;
		if(!std::isfinite(luma)){
			debugNanCells++;
			continue;
		}

		debugValidColorCells++;
		debugAvgLuma += luma;
		debugMinLuma = std::min(debugMinLuma, luma);
		debugMaxLuma = std::max(debugMaxLuma, luma);
		if(luma < 0.03f){
			debugDarkCells++;
		}
	}

	if(debugValidColorCells > 0){
		debugAvgLuma /= static_cast<float>(debugValidColorCells);
	}else{
		debugMinLuma = 0.0f;
	}
}

//--------------------------------------------------------------
void ofApp::sanitizeTrailFields(){
	for(size_t i = 0; i < trailColorWeightField.size(); ++i){
		float& weight = trailColorWeightField[i];
		ofFloatColor& sum = trailColorField[i];

		if(!std::isfinite(weight) || weight < 0.0f || !std::isfinite(sum.r) || !std::isfinite(sum.g) || !std::isfinite(sum.b)){
			influenceField[i] = 0.0f;
			weight = 0.0f;
			sum = ofFloatColor(0.0f, 0.0f, 0.0f, 1.0f);
			continue;
		}

		if(weight <= 0.0001f){
			continue;
		}

		ofFloatColor normalized = sum / weight;
		float luma = colorLuma(normalized);
		if(!std::isfinite(luma) || luma < 0.12f){
			sum = enforceMinLuma(normalized, 0.12f) * weight;
		}
	}
}
