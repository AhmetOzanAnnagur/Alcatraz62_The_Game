#include "stdafx.h"
#include "MyGame.h"

#pragma warning (disable: 4244)

#define SPEED_PLAYER	100		// walking
#define SPEED_RUN		170		// running (Shift)
#define SPEED_CRAWL		60		// crawling through the ventilation ducts
#define SPEED_GUARD		80		// slower than the player, so the player can get away

#define CRAWL_TILES		"vosH"	// inside the ducts the player crawls

#define TILE_SIZE			64
#define CHARACTER_RADIUS	20	// half the size of a character's collision box; smaller than half a tile, so characters fit through corridors
#define GUARD_STOP_DISTANCE	32	// a guard this close to the player stops instead of jittering on top of them
#define DETECTION_RADIUS	300	// guards notice the player within this distance (about 4.5 tiles)
#define WAYPOINT_REACHED	4	// a guard this close to a waypoint moves on to the next one

/////////////////////////////////////////////////////
// Levels
//
// Map legend - one character per 64 x 64 tile:
//   #  wall               .  floor             |  cell bars          b  bed
//   S  vent in the cell wall (the player scrapes it open in level 1)
//   v  ventilation duct   o  vent grille above a guard corridor   s  safe, dark part of the duct
//   _  guard corridor (below the ducts; the player cannot go there)  H  ladder up to the roof (exit)
//   r  roof               =  roof edge         c  chimney            L  searchlight
//   h  roof hatch         D  drainpipe down to the yard (exit)
//   ,  grass              z  sand              ~  water              f  fence
//   R  rock               E  raft (escape!)

#define LEVEL_COUNT		4
#define PLAYER_WALKABLE	".bvosHrhD,zE"		// tiles the player can stand on
#define GUARD_WALKABLE	"._or,z"			// tiles the guards can stand on

LEVEL levels[LEVEL_COUNT] =
{
	{ "Level 1 - The Cell Block",
	  { "#####S#######",
		"#b.#b.#b.#b.#",
		"#..#..#..#..#",
		"#||#||#||#||#",
		"#...........#",
		"#...........#",
		"#||#||#||#||#",
		"#..#..#..#..#",
		"#.b#.b#.b#.b#",
		"#############" }, 5, 2 },
 
	{ "Level 2 - The Utility Corridors",
	  { "####################",
		"#####_####_####_##H#",
		"#####ovvvvovvvvovvv#",
		"#####_#ss#_#ss#_##v#",
		"#####_#ss#_#ss#_##v#",
		"#####_##v#_##v#_##v#",
		"#vvvvovvvvovvvvovvv#",
		"#v###_####_####_####",
		"#v###_####_####_####",
		"#ss##_####_####_####",
		"#ss##____________###",
		"####################" }, 1, 10 },

	{ "Level 3 - The Rooftop",
	  { "========================================",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"=rrrrrrLrrrrrrrrrrrrrrrrrLrrrrrrrrrrrrr=",
		"=rrccrrrrrrrrccrrrrrrrcrrrrrrrrrccrrrrr=",
		"=rrccrrrrrrrrccrrrrrrrcrrrrrrrrrccrrrrr=",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrD=",
		"=rrrrrrrccrrrrrrrrrccrrrrrrrrcrrrrrrrrr=",
		"=rrrrrrrccrrrrLrrrrccrrrrrrrrcrrrrLrrrr=",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"=rcrrrrrrrrrrrrrccrrrrrrrrcrrrrrrrrccrr=",
		"=rhrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"========================================" }, 2, 10 },

	{ "Level 4 - The Yard and the Shore",
	  { "####################",
		"f,,,,,,,,,,,,,,,,,,f",
		"f,,,,,,,,,,,,,,,,,,f",
		"f,,,,,,,,,,,,,,,,,,f",
		"ffffffff,,ffffffffff",
		"zzzzzRzzzzzzzzzRzzzz",
		"zzzzzzzzzzzzzzzzzzzz",
		"zzzRzzzzzzzzzzzzzzzz",
		"~~~zzzzzzzzzzzzzz~~~",
		"~~~~~zzzzzEzzzz~~~~~",
		"~~~~~~~~~~~~~~~~~~~~",
		"~~~~~~~~~~~~~~~~~~~~" }, 17, 1 },
};

// The image drawn for each map symbol (the files are in the images folder)
struct TILE_IMAGE { char symbol; char* file; };
TILE_IMAGE tileImages[] =
{
	{ '#', "tile_wall.png" },	{ '.', "tile_floor.png" },		{ '|', "tile_bars.png" },		{ 'b', "tile_bed.png" },
	{ 'S', "tile_scrapevent.png" },	{ 'v', "tile_vent.png" },	{ 'o', "tile_grille.png" },		{ 's', "tile_safe.png" },
	{ '_', "tile_corridor.png" },	{ 'H', "tile_ladder.png" },	{ 'r', "tile_roof.png" },		{ '=', "tile_parapet.png" },
	{ 'c', "tile_chimney.png" },	{ 'L', "tile_searchlight.png" },	{ 'h', "tile_hatch.png" },	{ 'D', "tile_drainpipe.png" },
	{ ',', "tile_grass.png" },	{ 'z', "tile_sand.png" },		{ '~', "tile_water.png" },		{ 'f', "tile_fence.png" },
	{ 'R', "tile_rock.png" },	{ 'E', "tile_raft.png" },
};

char* TileImage(char symbol)
{
	for (TILE_IMAGE& tile : tileImages)
		if (tile.symbol == symbol)
			return tile.file;
	return "tile_wall.png";		// unknown symbol
}


/////////////////////////////////////////////////////
// Characters

// Loads a character sheet made for this game: 4 frames x 16 rows, 64 x 64 pixels each.
// Rows from the top: idle, walk, run and crawl, each facing down (D), left (L), right (R) and up (U).
// Animation names are the mode plus the direction, for example "walkL" or "crawlU".
void LoadCharacter(CSprite* pSprite, char* file)
{
	char* modes[] = { "idle", "walk", "run", "crawl" };
	char* directions[] = { "D", "L", "R", "U" };
	for (int m = 0; m < 4; m++)
		for (int d = 0; d < 4; d++)
		{
			int row = 15 - (m * 4 + d);			// GFC counts sheet rows from the bottom
			int lastFrame = (m == 0) ? 0 : 3;	// idle is a single frame
			string name = string(modes[m]) + directions[d];
			pSprite->LoadAnimation(file, (char*)name.c_str(), CSprite::Sheet(4, 16).Row(row).From(0).To(lastFrame));

			// lying still on the ground: the first crawling frame
			if (m == 3)
				pSprite->LoadAnimation(file, (char*)(string("lie") + directions[d]).c_str(), CSprite::Sheet(4, 16).Row(row).From(0).To(0));
		}
}

CMyGame::CMyGame(void) :
	m_player(0, 0, "char_prisoner.png", 0)
{
	m_pKiller = NULL;
	m_pLevel = NULL;
	m_mapWidth = m_mapHeight = 0;
}

CMyGame::~CMyGame(void)
{
}

// MATHS! Intersection function
// Provides information about the interception point between the line segments: a-b  and c-d
// Returns true if the lines intersect (not necessarily  within the segments); false if they are parallel
// k1 (returned value): position of the intersection point along a-b direction:
//                      k1==0: at the point a; 0>k1>1: between a and b; k1==1: at b; k1<0 beyond a; k1>1: beyond b
// k2 (returned value): position of the intersection point along c-d direction
//                      k2==0: at the point c; 0>k2>1: between c and d; k2==1: at d; k2<0 beyond c; k2>1: beyond d
// Intersection point can be found as X = a + k1 * (b - a) = c + k2 (d - c)
bool Intersection(CVector a, CVector b, CVector c, CVector d, float &k1, float &k2)
{
	CVector v1 = b - a;
	CVector v2 = d - c;
	CVector con = c - a;
	float det = v1.m_x * v2.m_y - v1.m_y * v2.m_x;
	if (det != 0)
	{
		k1 = (v2.m_y * con.m_x - v2.m_x * con.m_y) / det;
		k2 = (v1.m_y * con.m_x - v1.m_x * con.m_y) / det;
		return true;
	}
	else
		return false;
}

// returns true is the line segments a-b and c-d intersect
bool Intersection(CVector a, CVector b, CVector c, CVector d)
{
	float k1, k2;
	if (!Intersection(a, b, c, d, k1, k2))
		return false;
	return k1 >= 0 && k1 <= 1.f && k2 >= 0 && k2 <= 1.f;
}


/////////////////////////////////////////////////////
// Map helpers

// The map is written top row first, but GFC's y axis points up, so row 0 of the map is the top: y = height - 1
char CMyGame::TileAt(int x, int y)
{
	if (!m_pLevel || x < 0 || x >= m_mapWidth || y < 0 || y >= m_mapHeight)
		return '#';
	return m_pLevel->map[m_mapHeight - 1 - y][x];
}

char CMyGame::TileUnder(CVector pos)
{
	return TileAt((int)floorf(pos.m_x / TILE_SIZE), (int)floorf(pos.m_y / TILE_SIZE));
}

// GFC adds a scroll offset to everything it draws (sprites, lines and text). Moving the world left by the
// camera's position makes the camera follow the player. A map smaller than the window is centred instead.
void CMyGame::SetCamera(CGraphics* g)
{
	auto scroll = [](float mapSize, float windowSize, float playerPos)
	{
		if (mapSize <= windowSize)
			return (windowSize - mapSize) / 2;						// small map: centre it
		float camera = playerPos - windowSize / 2;					// big map: keep the player in the middle...
		camera = max(0.f, min(camera, mapSize - windowSize));		// ...but never show beyond the edge of the map
		return -camera;
	};
	g->SetScrollPos(CVector(scroll(m_mapWidth * TILE_SIZE, g->GetWidth(), m_player.GetPosition().m_x),
							scroll(m_mapHeight * TILE_SIZE, g->GetHeight(), m_player.GetPosition().m_y)));
}


/////////////////////////////////////////////////////
// Movement helpers

// Tests the four corners of the character's collision box against the map.
// walkable lists the tile symbols this character may stand on (PLAYER_WALKABLE or GUARD_WALKABLE).
bool CMyGame::IsBlocked(CVector pos, char* walkable)
{
	for (int dx : { -CHARACTER_RADIUS, CHARACTER_RADIUS })
		for (int dy : { -CHARACTER_RADIUS, CHARACTER_RADIUS })
		{
			int x = (int)floorf((pos.m_x + dx) / TILE_SIZE);
			int y = (int)floorf((pos.m_y + dy) / TILE_SIZE);
			if (!strchr(walkable, TileAt(x, y)))
				return true;
		}
	return false;
}

// Lets the sprite move by its velocity, then undoes any part of the move that ends on a blocked tile.
// X and Y are checked separately, so a character moving diagonally into a wall slides along it.
void CMyGame::MoveWithCollision(CSprite* pSprite, char* walkable)
{
	CVector oldPos = pSprite->GetPosition();
	pSprite->Update(GetTime());
	CVector newPos = pSprite->GetPosition();

	if (IsBlocked(CVector(newPos.m_x, oldPos.m_y), walkable))
		newPos.m_x = oldPos.m_x;
	if (IsBlocked(newPos, walkable))
		newPos.m_y = oldPos.m_y;

	pSprite->SetPosition(newPos);
}

// Plays the animation for the movement mode ("walk", "run" or "crawl") in the direction of movement.
// When moving diagonally, the horizontal direction is used. A sprite that stops keeps facing the same way
// and stands ("idle") - or, when crawling, lies still ("lie").
void CMyGame::UpdateAnimation(CSprite* pSprite, char* mode)
{
	CVector v = pSprite->GetVelocity();
	bool crawling = strcmp(mode, "crawl") == 0;

	// direction letter: the current one (last letter of the animation name), or the direction of movement
	const char* current = pSprite->GetCurrentAnimation();
	char direction = current ? current[strlen(current) - 1] : 'D';
	if (v.Length() > 0)
	{
		if (fabs(v.m_x) >= fabs(v.m_y))
			direction = v.m_x > 0 ? 'R' : 'L';
		else
			direction = v.m_y > 0 ? 'U' : 'D';
	}

	string name;
	int fps;
	if (v.Length() == 0)
		{ name = crawling ? "lie" : "idle";	fps = 1; }
	else
		{ name = mode;	fps = crawling ? 6 : strcmp(mode, "run") == 0 ? 12 : 8; }
	name += direction;

	// only switch when the animation changes, otherwise it would restart from the first frame every frame
	if (!pSprite->IsAnimationPlaying((char*)name.c_str()))
		pSprite->SetAnimation((char*)name.c_str(), fps);
}


/////////////////////////////////////////////////////
// Pathfinding

// A* algorithm: the Dijkstra algorithm from the lectures, but the open node chosen next is the one
// with the lowest estimated total length: cost so far + straight-line distance to the goal (heuristic).
// Fills path with node indices from nStart to nGoal. Returns false if there is no path.
bool PathFind(vector<NODE>& graph, int nStart, int nGoal, vector<int>& path)
{
	CVector goalPos = graph[nGoal].pos;
	auto estimate = [&](int i) { return graph[i].costSoFar + Distance(graph[i].pos, goalPos); };

	// mark all nodes in the graph as unvisited, then open the start node
	for (NODE& node : graph)
		node.open = node.closed = false;
	list<int> open;
	graph[nStart].open = true;
	graph[nStart].costSoFar = 0;
	graph[nStart].nConnection = -1;
	open.push_back(nStart);

	while (!open.empty())
	{
		// select the current node: the open node with the lowest estimated total length
		list<int>::iterator iCurrent = min_element(open.begin(), open.end(), [&](int i, int j) { return estimate(i) < estimate(j); });
		int curNode = *iCurrent;
		if (curNode == nGoal)
			break;

		for (CONNECTION& connection : graph[curNode].conlist)
		{
			NODE& endNode = graph[connection.nEnd];
			float newCostSoFar = graph[curNode].costSoFar + connection.cost;

			// Closed nodes are skipped: because the heuristic is a straight-line distance, a closed node
			// already has its best cost (so no node ever needs re-opening on this graph)
			if (endNode.closed)
				continue;
			// for open nodes, ignore if the current route is not better than the old one
			if (endNode.open && endNode.costSoFar <= newCostSoFar)
				continue;

			// a better route found
			endNode.costSoFar = newCostSoFar;
			endNode.nConnection = curNode;
			if (!endNode.open)
			{
				endNode.open = true;
				open.push_back(connection.nEnd);
			}
		}

		// close the current node
		graph[curNode].closed = true;
		open.erase(iCurrent);
	}

	if (open.empty())
		return false;	// path not found

	// collect the path, from the goal back to the start, then reverse it
	for (int i = nGoal; i >= 0; i = graph[i].nConnection)
		path.push_back(i);
	reverse(path.begin(), path.end());
	return true;
}

// One node per tile a guard can walk on, connected to its walkable neighbours (left, right, up, down and diagonal).
// A diagonal connection is only added if both tiles beside it are walkable, so guards never cut a wall corner.
// Called at the start of every level, because each level has its own map.
void CMyGame::CreateGraph()
{
	auto isFloor = [this](int x, int y) { return strchr(GUARD_WALKABLE, TileAt(x, y)) != NULL; };

	// nodes
	m_graph.clear();
	for (int y = 0; y < m_mapHeight; y++)
		for (int x = 0; x < m_mapWidth; x++)
			if (isFloor(x, y))
			{
				m_nodeAt[y][x] = (int)m_graph.size();
				m_graph.push_back(NODE{ CVector(x * TILE_SIZE + TILE_SIZE / 2, y * TILE_SIZE + TILE_SIZE / 2) });
			}
			else
				m_nodeAt[y][x] = -1;

	// connections
	for (int y = 0; y < m_mapHeight; y++)
		for (int x = 0; x < m_mapWidth; x++)
		{
			if (!isFloor(x, y))
				continue;
			NODE& node = m_graph[m_nodeAt[y][x]];
			for (int dy = -1; dy <= 1; dy++)
				for (int dx = -1; dx <= 1; dx++)
				{
					if (dx == 0 && dy == 0) continue;
					if (!isFloor(x + dx, y + dy)) continue;
					if (dx != 0 && dy != 0 && !(isFloor(x + dx, y) && isFloor(x, y + dy))) continue;	// diagonal past a wall corner

					int nEnd = m_nodeAt[y + dy][x + dx];
					node.conlist.push_back(CONNECTION{ nEnd, Distance(node.pos, m_graph[nEnd].pos) });
				}
		}
}

int CMyGame::NodeAt(CVector pos)
{
	int x = (int)floorf(pos.m_x / TILE_SIZE);
	int y = (int)floorf(pos.m_y / TILE_SIZE);
	if (x < 0 || x >= m_mapWidth || y < 0 || y >= m_mapHeight)
		return -1;
	return m_nodeAt[y][x];
}

void CMyGame::PlanPath(CGuard* pGuard, int goalNode)
{
	pGuard->goalNode = goalNode;
	pGuard->waypoints.clear();

	int startNode = NodeAt(pGuard->GetPosition());
	vector<int> path;
	if (startNode < 0 || !PathFind(m_graph, startNode, goalNode, path))
		return;

	// the first node is the tile the guard is already standing on, so it is skipped
	for (unsigned i = 1; i < path.size(); i++)
		pGuard->waypoints.push_back(m_graph[path[i]].pos);
}

void CMyGame::FollowPath(CGuard* pGuard, CVector target)
{
	// drop the waypoints the guard has reached
	while (!pGuard->waypoints.empty() && Distance(pGuard->GetPosition(), pGuard->waypoints.front()) < WAYPOINT_REACHED)
		pGuard->waypoints.pop_front();

	CVector next = pGuard->waypoints.empty() ? target : pGuard->waypoints.front();
	pGuard->SetVelocity(Normalise(next - pGuard->GetPosition()) * SPEED_GUARD);
}


/////////////////////////////////////////////////////
// Per-Frame Callback Funtions (must be implemented!)

void CMyGame::OnUpdate()
{
	if (!IsGameMode()) return;

	// Player control: WASD keys are added together, so two keys give diagonal movement
	CVector dir(0, 0);
	if (IsKeyDown(SDLK_a)) dir.m_x -= 1;
	if (IsKeyDown(SDLK_d)) dir.m_x += 1;
	if (IsKeyDown(SDLK_w)) dir.m_y += 1;
	if (IsKeyDown(SDLK_s)) dir.m_y -= 1;

	// Movement mode: crawling inside the ventilation ducts, running while Shift is held, otherwise walking
	char* mode = "walk";
	float speed = SPEED_PLAYER;
	if (strchr(CRAWL_TILES, TileUnder(m_player.GetPosition())))
	{
		mode = "crawl";
		speed = SPEED_CRAWL;
	}
	else if (IsKeyDown(SDLK_LSHIFT) || IsKeyDown(SDLK_RSHIFT))
	{
		mode = "run";
		speed = SPEED_RUN;
	}

	m_player.SetVelocity(Normalise(dir) * speed);	// normalised, so diagonal movement is not faster
	UpdateAnimation(&m_player, mode);
	MoveWithCollision(&m_player, PLAYER_WALKABLE);

	// Level exits: the ladder (to the roof) and the drainpipe (to the yard) lead to the next level; the raft wins the game.
	// (Level 1 is left through the scraped vent - that comes with the scraping mechanic.)
	char tile = TileUnder(m_player.GetPosition());
	if (tile == 'H' || tile == 'D')
		NewLevel();
	else if (tile == 'E')
	{
		GameOver();
		return;
	}

	// Guards: chase the player within the detection radius, using A* to find a way around walls
	for (CGuard* pGuard : m_guards)
	{
		float distance = Distance(m_player.GetPosition(), pGuard->GetPosition());
		if (distance < DETECTION_RADIUS && distance > GUARD_STOP_DISTANCE)
		{
			// plan a new path only when the player has moved to another tile
			int playerNode = NodeAt(m_player.GetPosition());
			if (playerNode >= 0 && playerNode != pGuard->goalNode)
				PlanPath(pGuard, playerNode);
			FollowPath(pGuard, m_player.GetPosition());
		}
		else
			pGuard->SetSpeed(0);	// player out of range (or already reached): stop, but keep the direction the guard is facing
		UpdateAnimation(pGuard, "walk");
		MoveWithCollision(pGuard, GUARD_WALKABLE);
	}

	// LINE OF SIGHT TEST
	for (CSprite* pGuard : m_guards)
	{
		// by default, we assume each guard can become a killer
		m_pKiller = pGuard;

		// browse through all tiles - if line of sight test shows any tile to obscure the player, then we have no killer after all
		for (CSprite* pTile : m_tiles)
		{
			// Check intersection of the "Guard - Player" sight line with both diagonals of the tile.
			// If there is intersection - there is no killer - so, m_pKiller = NULL;

			// TO DO:
			// Call the Intersection function twice, once for each diagonal of the tile
			// If the function returns true in any case, call the following:
				m_pKiller = NULL;
			


			if (m_pKiller == NULL)
				break;	// small optimisation, if line of sight test already failed, no point to look further
		}

		// if the player is in plain sight of the guard...
		if (m_pKiller)
		{
			// Additional test - only killing if the player within 60 degrees from the guard's front (they have no eyes in the back of their head)
			CVector v = m_player.GetPosition() - pGuard->GetPosition();
			
			// TO DO: Calculate the Dot Product of the displacement vector (v - calculated above) and the guard's velocity vector.
			// Normalise both vectors for the dot!
			// If the result is greater than 0.5, the player is within 60 degrees from the front of the guard.
			// Otherwise, the guard should not see the player (again, m_pKiller = NULL)
		
		


		
		}
		
		// if still the killer found - the game is over and look no more!
		if (m_pKiller)
		{
			GameOver();
			return;
		}
	}
}

void CMyGame::OnDraw(CGraphics* g)
{
	// the world, seen through the camera
	SetCamera(g);
	m_tiles.for_each(&CSprite::Draw, g);
	m_player.Draw(g);
	for (CSprite* pGuard : m_guards)
		pGuard->Draw(g);
	if (m_pKiller)
		g->DrawLine(m_pKiller->GetPosition(), m_player.GetPosition(), 4, CColor::Red());

	// text stays in place on the screen, so the camera scroll is switched off for it
	g->ResetScrollPos();
	if (m_pLevel)
		*g << font(20) << color(CColor::White()) << top << left << m_pLevel->name << endl;

	if (m_pKiller)
		*g << font(48) << color(CColor::Red()) << vcenter << center << "WASTED!" << endl;
	else if (IsGameOver())
		*g << font(48) << color(CColor::DarkBlue()) << vcenter << center << "YOU ESCAPED FROM ALCATRAZ" << endl;
}

/////////////////////////////////////////////////////
// Game Life Cycle

// one time initialisation
void CMyGame::OnInitialize()
{
	// Prepare the Player for the first use (the map tiles are created in OnStartLevel)
	LoadCharacter(&m_player, "char_prisoner.png");

	// The guards are added back level by level, together with their patrol routes, in the guard AI step
	// (each one will be created with: LoadCharacter(pGuard, "char_guard.png"))
}

// called when a new game is requested (e.g. when F2 pressed)
// use this function to prepare a menu or a welcome screen
void CMyGame::OnDisplayMenu()
{
	StartGame();	// exits the menu mode and starts the game mode
}

// called when a new game is started
// as a second phase after a menu or a welcome screen
void CMyGame::OnStartGame()
{
	// GFC calls OnStartLevel(1) right after this, which sets up the map and places the player
	m_pKiller = NULL;
}

// called when a new level started - first call for nLevel = 1
// Ctrl+Shift+1...4 jumps to a level (built into GFC) - handy for testing
void CMyGame::OnStartLevel(Sint16 nLevel)
{
	if (nLevel < 1 || nLevel > LEVEL_COUNT)
		return;		// level 0 is the menu
	m_pLevel = &levels[nLevel - 1];

	// map size: the length of a row, and the number of rows
	m_mapWidth = (int)strlen(m_pLevel->map[0]);
	m_mapHeight = 0;
	while (m_mapHeight < MAP_MAX_H && m_pLevel->map[m_mapHeight])
		m_mapHeight++;

	// one sprite per tile, at the tile's centre
	m_tiles.delete_all();
	for (int y = 0; y < m_mapHeight; y++)
		for (int x = 0; x < m_mapWidth; x++)
			m_tiles.push_back(new CSprite(x * TILE_SIZE + TILE_SIZE / 2, y * TILE_SIZE + TILE_SIZE / 2, TileImage(TileAt(x, y)), 0));

	// navigation graph for this map (used by the guards)
	CreateGraph();

	// the player starts on the level's start tile (startY is counted from the top, like the map)
	m_player.SetPosition(m_pLevel->startX * TILE_SIZE + TILE_SIZE / 2, (m_mapHeight - 1 - m_pLevel->startY) * TILE_SIZE + TILE_SIZE / 2);
	m_player.SetVelocity(0, 0);
	m_player.SetAnimation("idleD");
}

// called when the game is over
void CMyGame::OnGameOver()
{
}

// one time termination code
void CMyGame::OnTerminate()
{
}

/////////////////////////////////////////////////////
// Keyboard Event Handlers

void CMyGame::OnKeyDown(SDLKey sym, SDLMod mod, Uint16 unicode)
{
	if (sym == SDLK_F4 && (mod & (KMOD_LALT | KMOD_RALT)))
		StopGame();
	if (sym == SDLK_SPACE)
		PauseGame();
	if (sym == SDLK_F2)
		NewGame();


}

void CMyGame::OnKeyUp(SDLKey sym, SDLMod mod, Uint16 unicode)
{
}


/////////////////////////////////////////////////////
// Mouse Events Handlers

void CMyGame::OnMouseMove(Uint16 x,Uint16 y,Sint16 relx,Sint16 rely,bool bLeft,bool bRight,bool bMiddle)
{
}

void CMyGame::OnLButtonDown(Uint16 x, Uint16 y)
{
	CVector v(x, y);	// destination
}

void CMyGame::OnLButtonUp(Uint16 x,Uint16 y)
{
}

void CMyGame::OnRButtonDown(Uint16 x,Uint16 y)
{
}

void CMyGame::OnRButtonUp(Uint16 x,Uint16 y)
{
}

void CMyGame::OnMButtonDown(Uint16 x,Uint16 y)
{
}

void CMyGame::OnMButtonUp(Uint16 x,Uint16 y)
{
}
