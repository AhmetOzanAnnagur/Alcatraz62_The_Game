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
	float lookTimer = 0;		// seconds of looking left (INVESTIGATE)

	CGuard() : CSprite(0, 0, "char_guard.png", 0) { }
};

class CMyGame : public CGame
{
	CSprite m_player;				// Player
	bool m_scraping;				// the player is scraping the vent right now (this makes noise)
	float m_scrapeProgress;			// 0 to 1; at 1 the vent is open

	vector<CGuard*> m_guards;		// Guards of the current level
	CGuard* m_pCatcher;				// The guard who caught the player (NULL if nobody has)

	CSpriteList m_tiles;			// Tiles of the current level (one sprite per tile, for drawing)
	LEVEL* m_pLevel;				// The current level
	int m_mapWidth, m_mapHeight;	// Size of the current level's map, in tiles

	vector<NODE> m_graph;					// Navigation graph for the guards
	int m_nodeAt[MAP_MAX_H][MAP_MAX_W];		// Graph node index for each tile (-1 for walls)

	// Map helpers
	char TileAt(int x, int y);		// map symbol at tile (x, y), y counted up from the bottom; '#' outside the map
	char TileUnder(CVector pos);	// map symbol of the tile containing the point pos
	CVector TileCentre(int col, int row);	// centre of a map tile given as column and row counted from the top (like the map strings)
	void SetCamera(CGraphics* g);	// scrolls the view to follow the player (or centres a map smaller than the window)

	// Movement helpers (used by the player and the guards)
	bool IsBlocked(CVector pos, char* walkable);					// true if a character at pos would overlap a tile not listed in walkable
	void MoveWithCollision(CSprite* pSprite, char* walkable);		// moves the sprite by its velocity, sliding along blocked tiles
	void UpdateAnimation(CSprite* pSprite, char* mode);			// plays the "walk", "run" or "crawl" animation matching the sprite's direction

	// Pathfinding helpers (used by the guards)
	void CreateGraph();									// builds m_graph and m_nodeAt from the tile layout
	int NodeAt(CVector pos);							// graph node of the tile at pos (-1 if none)
	int NearestNode(CVector pos);						// graph node closest to pos (-1 if the graph is empty)
	void PlanPath(CGuard* pGuard, CVector place);		// runs A* from the guard's tile to the tile at place and stores the path
	void FollowPath(CGuard* pGuard, float speed);		// walks along the stored path; stops when it is used up

	// Guard AI: a finite state machine (level 1 adds hearing)
	void AddGuard(vector<CVector> route);						// creates a guard that patrols the route
	bool CanHear(CGuard* pGuard);								// the player is scraping within NOISE_RADIUS
	void ChangeState(CGuard* pGuard, GUARD_STATE newState);		// entry actions - run ONCE when the state changes
	void UpdateGuard(CGuard* pGuard, float dt);					// actions and transitions - run EVERY frame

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
