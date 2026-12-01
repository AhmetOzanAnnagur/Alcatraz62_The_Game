#pragma once

// Largest map size in tiles. The window shows 20 x 12 tiles; a wider map scrolls with the player.
#define MAP_MAX_W	64
#define MAP_MAX_H	12

// One level: a tile map written top row first (exactly as it appears on screen).
// All rows must have the same length; the map's width and height are taken from the rows.
struct LEVEL
{
	char* name;					// shown at the top of the screen
	char* map[MAP_MAX_H];		// one character per 64 x 64 tile (see the legend in MyGame.cpp); unused rows stay NULL
	int startX, startY;			// player start tile: column, and row counted from the top
	bool dark;					// a dark level: the player sees only what is near him or in a guard's flashlight
	bool night;					// night outside: the whole level is drawn darker
};

// Navigation graph, as in the pathfinding lectures: one node in the centre of every floor tile
struct CONNECTION
{
	int nEnd;					// index of the destination node
	float cost;					// cost of the transition (distance between the tile centres)
};

struct NODE
{
	CVector pos;				// centre of the tile
	list<CONNECTION> conlist;	// connections to the neighbouring floor tiles
	float costSoFar;			// the fields below are working data for PathFind
	int nConnection;			// previous node on the best route found so far
	bool open, closed;
};

// The guard's states (a finite state machine, as in the Spiders Attack workshop)
enum GUARD_STATE { PATROL, INVESTIGATE, RETURN, ALARM };

// A guard: a sprite with a state machine, a patrol route and an A* path
class CGuard : public CSprite
{
public:
	GUARD_STATE state = PATROL;
	vector<CVector> route;		// patrol waypoints, walked in a loop
	int routeIndex = 0;			// the waypoint he is walking to
	list<CVector> path;			// A* path (tile centres) when he leaves the route; empty = arrived
	CVector noisePos;			// where the noise he is investigating came from
	CVector checkPos;			// the place he goes to check (level 2: the grille nearest to the noise)
	float lookTimer = 0;		// seconds of looking left (INVESTIGATE)

	CGuard() : CSprite(0, 0, "char_guard.png", 0) { }
};

// A searchlight on the roof (level 3): a finite state machine, too
enum LIGHT_STATE { SWEEP, TRACK, SEARCH };

struct SEARCHLIGHT
{
	CVector pos;				// the lamp: centre of its tile
	float angle;				// where the beam points, in degrees - like a compass: 0 is up, 90 is right
	float sweepSpeed;			// degrees per second while sweeping round (negative: anticlockwise)
	LIGHT_STATE state;
	CVector lastSeen;			// where it last saw the player
	float searchTimer;			// seconds of searching left (SEARCH)
};

class CMyGame : public CGame
{
	CSprite m_player;				// Player
	bool m_scraping;				// the player is scraping the vent right now (level 1)
	float m_scrapeProgress;			// 0 to 1; at 1 the vent is open
	float m_noise;					// how far the player's noise can be heard right now (0 = silent): scraping is loud, crawling quieter

	vector<CGuard*> m_guards;		// Guards of the current level
	CGuard* m_pCatcher;				// The guard who caught the player (NULL if nobody has)
	bool m_caught;					// the player has been caught (by a guard or a searchlight)

	vector<SEARCHLIGHT> m_lights;	// Searchlights of the current level
	float m_timeInLight;			// seconds the player has been in a searchlight's beam without a break

	CSoundPlayer m_soundPlayer;		// Sound effects (OGG files in the sounds folder)
	CSound m_scrapeSound;			// scraping the vent open (level 1)
	CSound m_crawlSound;			// crawling through the ducts (level 2)
	CSound* m_pLoopSound;			// the looping sound now playing or paused (NULL if none)

	CSprite m_raft;					// the escape scene (level 4): the raft that sails away with the player
	bool m_sailing;					// the player is on the raft, sailing out to sea

	CSpriteList m_tiles;			// Tiles of the current level (one sprite per tile, for drawing)
	CSprite m_corridorFloor;		// the corridor floor, drawn under the ducts in dark levels
	LEVEL* m_pLevel;				// The current level
	int m_mapWidth, m_mapHeight;	// Size of the current level's map, in tiles

	vector<NODE> m_graph;					// Navigation graph for the guards
	int m_nodeAt[MAP_MAX_H][MAP_MAX_W];		// Graph node index for each tile (-1 for walls)

	// Map helpers
	char TileAt(int x, int y);		// map symbol at tile (x, y), y counted up from the bottom; '#' outside the map
	char TileUnder(CVector pos);	// map symbol of the tile containing the point pos
	CVector TileCentre(int col, int row);	// centre of a map tile given as column and row counted from the top (like the map strings)
	CVector TileCentreAt(CVector pos);		// centre of the tile containing the point pos
	void SetCamera(CGraphics* g);	// scrolls the view to follow the player (or centres a map smaller than the window)
	CRectangle SkipButton();		// the "skip level" button in the top right corner of the window (for testing)
	CRectangle ReplayButton();		// the "play again" button under the message at the end of the game
	void PlayLoop(CSound* pSound);	// keeps the sound looping while the player makes that noise (NULL: pause it)
	void DrawDarkLevel(CGraphics* g);		// dark levels: the corridors with the guards and their light below, the ducts on top
	void DrawFlashlight(CGraphics* g, CGuard* pGuard);	// the guard's flashlight: a cone of light

	// Movement helpers (used by the player and the guards)
	bool IsBlocked(CVector pos, char* walkable);					// true if a character at pos would overlap a tile not listed in walkable
	void MoveWithCollision(CSprite* pSprite, char* walkable);		// moves the sprite by its velocity, sliding along blocked tiles
	void UpdateAnimation(CSprite* pSprite, char* mode);			// plays the "walk", "run" or "crawl" animation matching the sprite's direction

	// Pathfinding helpers (used by the guards)
	void CreateGraph();									// builds m_graph and m_nodeAt from the tile layout
	int NodeAt(CVector pos);							// graph node of the tile at pos (-1 if none)
	int NearestNode(CVector pos, char* symbols);		// graph node closest to pos, on one of the tile symbols listed (-1 if none)
	void PlanPath(CGuard* pGuard, CVector place);		// runs A* from the guard's tile to the tile at place and stores the path
	void FollowPath(CGuard* pGuard, float speed);		// walks along the stored path; stops when it is used up

	// Guard perception (level 2): the flashlight
	bool LineOfSight(CVector from, CVector to, char* clear);	// all the tiles between the two points are listed in clear
	bool InFlashlight(CGuard* pGuard, CVector pos);				// the point is inside the guard's flashlight beam (a vision cone)

	// Guard AI: a finite state machine (level 1 adds hearing, level 2 adds sight)
	void AddGuard(vector<CVector> route);						// creates a guard that patrols the route
	bool CanHear(CGuard* pGuard);								// the player's noise reaches the guard
	bool IsBeingChecked(CGuard* pGuard, CVector tilePos);		// the tile is the grille the guard is checking, or a duct tile next to it
	bool CanSee(CGuard* pGuard);								// the guard's light reaches the grille he checks, and the player is there
	void ChangeState(CGuard* pGuard, GUARD_STATE newState);		// entry actions - run ONCE when the state changes
	void UpdateGuard(CGuard* pGuard, float dt);					// actions and transitions - run EVERY frame

	// Searchlight AI (level 3): a vision cone that sweeps round, follows the player and searches for him
	void AddSearchlight(int col, int row, float angle, float sweepSpeed);	// a searchlight on the tile (column, row from the top)
	bool InBeam(SEARCHLIGHT& light, CVector pos);				// the point is in the beam: inside the cone, and no chimney in between
	void TurnTowards(SEARCHLIGHT& light, CVector target, float dt);	// turns the beam towards the target, at most TRACK_TURN_SPEED
	void UpdateSearchlight(SEARCHLIGHT& light, float dt);		// the state machine: actions and transitions, every frame
	void DrawSearchlight(CGraphics* g, SEARCHLIGHT& light);	// the beam, with the shadows of the chimneys

public:
	CMyGame(void);
	~CMyGame(void);

	// Per-Frame Callback Funtions (must be implemented!)
	virtual void OnUpdate();
	virtual void OnDraw(CGraphics* g);

	// Game Life Cycle
	virtual void OnInitialize();
	virtual void OnDisplayMenu();
	virtual void OnStartGame();
	virtual void OnStartLevel(Sint16 nLevel);
	virtual void OnGameOver();
	virtual void OnTerminate();

	// Keyboard Event Handlers
	virtual void OnKeyDown(SDLKey sym, SDLMod mod, Uint16 unicode);
	virtual void OnKeyUp(SDLKey sym, SDLMod mod, Uint16 unicode);

	// Mouse Events Handlers
	virtual void OnMouseMove(Uint16 x,Uint16 y,Sint16 relx,Sint16 rely,bool bLeft,bool bRight,bool bMiddle);
	virtual void OnLButtonDown(Uint16 x,Uint16 y);
	virtual void OnLButtonUp(Uint16 x,Uint16 y);
	virtual void OnRButtonDown(Uint16 x,Uint16 y);
	virtual void OnRButtonUp(Uint16 x,Uint16 y);
	virtual void OnMButtonDown(Uint16 x,Uint16 y);
	virtual void OnMButtonUp(Uint16 x,Uint16 y);
};
