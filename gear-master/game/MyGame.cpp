#include "stdafx.h"
#include "MyGame.h"

#pragma warning (disable: 4244)
#pragma comment (lib, "SDL_mixer.lib")	// the sound library under GFC - called directly to pause and resume the sound effects

#define SPEED_PLAYER	100		// walking
#define SPEED_RUN		170		// running (Shift)
#define SPEED_CRAWL		60		// crawling through the ventilation ducts

#define CRAWL_TILES		"vVosH"	// inside the ducts the player crawls

#define TILE_SIZE			64
#define CHARACTER_RADIUS	20	// half the size of a character's collision box; smaller than half a tile, so characters fit through corridors
#define WAYPOINT_REACHED	4	// a guard this close to a waypoint moves on to the next one

// Guards (the design values from the level 1 worksheet)
#define LOOK_TIME			3.f		// seconds a guard looks at the place he came to check
#define PATROL_SPEED		70		// guard walking his route, or back to it
#define INVESTIGATE_SPEED	110		// guard hurrying to check a noise

// Level 1: scraping the vent open
#define SCRAPE_TIME			20.f	// seconds of scraping to open the vent (12 s in the worksheet was too easy: the vent opened before the guard came round)
#define SCRAPE_NOISE		256		// scraping is loud: guards hear it closer than this (4 tiles)

// Level 2: crawling through the dark ducts, above the guards and their flashlights
#define CRAWL_NOISE			160		// crawling is quieter: guards hear it closer than this (2.5 tiles)
#define SIGHT_RADIUS		256		// in the dark, the player sees this far (4 tiles)
#define FLASHLIGHT_RANGE	192		// how far the beam reaches (3 tiles)
#define FLASHLIGHT_ANGLE	30		// half the width of the beam, in degrees

// Level 3: searchlights on the roof at night
#define SEARCHLIGHT_RANGE	448		// a searchlight's beam is long: 7 tiles
#define SEARCHLIGHT_ANGLE	20		// half the width of the beam, in degrees
#define TRACK_TURN_SPEED	60		// degrees per second a searchlight can turn to follow the player
#define SEARCH_TIME			3.f		// seconds a searchlight searches around the place where it lost the player
#define SEARCH_SWING		25		// degrees it swings to each side while searching
#define CAUGHT_IN_LIGHT		2.f		// seconds in a beam (without a break) before the player is caught
#define ROOF_OPEN			"rhLD="	// roof tiles the light passes over - the chimneys block it

// Level 4: the escape scene
#define SAIL_SPEED			50		// pixels per second the raft drifts out to sea

/////////////////////////////////////////////////////
// Levels
//
// Map legend - one character per 64 x 64 tile:
//   #  wall               .  floor             |  cell bars          b  bed      B  bed with a sleeping prisoner
//   :  cell floor (looks like floor, but only prisoners are inside the cells - not part of the guards' graph)
//   S  vent in the cell wall (the player scrapes it open in level 1)
//   v  ventilation duct   o  vent grille above a guard corridor   s  safe, dark part of the duct
//   V  duct running right above a guard corridor (the guards walk underneath it)
//   _  guard corridor (below the ducts; the player cannot go there)  H  ladder up to the roof (exit)
//   r  roof               =  roof edge         c  chimney            L  searchlight
//   h  roof hatch         D  drainpipe down to the yard (exit)
//   ,  grass              z  sand              ~  water              f  fence
//   R  rock               E  raft (escape!)

#define LEVEL_COUNT		4
#define PLAYER_WALKABLE	".:bvVosHrhD,zE"	// tiles the player can stand on
#define GUARD_WALKABLE	"._oVr,z"			// tiles the guards can stand on

LEVEL levels[LEVEL_COUNT] =
{
	// Rows of cells face corridors (never back to back), and the corridors form loops round the blocks.
	// The player's cell is in the middle: its bars face the central corridor, so guards from every
	// corridor pass close by - and come round the corners (A*) to look in through the bars.
	// It is night: the other prisoners are asleep in their beds (B).
	{ "Level 1 - The Cell Block",
	  { "####################",
		"#B:#B:#:B###B:#:B###",
		"#::#::#::#.#::#::###",
		"#||#||#||#.#||#||###",
		"#..................#",
		"#.#||#||##.#######.#",
		"#.#::#::##.#S#####.#",
		"#.#B:#:B##.|:b#B:#.#",
		"#.########.|::#::#.#",
		"#..........####||#.#",
		"#..................#",
		"####################" }, 12, 8 },

	// Dark ducts (v) and the guards' corridors (_) below them. To cross a corridor the duct runs right above it
	// for a few tiles (V): the guards walk underneath. Each of those stretches has a grille (o): the player can
	// crawl over it, but a guard's flashlight shines up through it. The way out is the ladder (H) at the far
	// right - the player has to find it in the dark.
	{ "Level 2 - The Utility Corridors",
	  { "##############################",
		"#######_##vvvvvV#######_######",
		"####vvvV##v####V###vvvvV##vvH#",
		"####v##o##v####o###v###o##v#v#",
		"##v#v##Vvvv####Vvvvv###Vvvv#v#",
		"##v#v##_##v####_###v###_##v#v#",
		"##vvv##_vvvvvvvV###vvvvV##v#v#",
		"####vvvV####v##o####v##o####v#",
		"####v##o####v##Vvvvvv##Vvvvvv#",
		"####v##Vvvvvv##_#v#####_####v#",
		"#vvvv##_________________######",
		"##############################" }, 1, 10, true },

	// Night on the roof: searchlights (L) sweep round, and the chimneys (c) are the only cover. From the hatch (h)
	// the player has to reach the drainpipe (D) at the far right.
	{ "Level 3 - The Rooftop",
	  { "========================================",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"=rrrrrrLrrrrrrrrrrrrrrrrrLrrrrrrrrrrrrr=",
		"=rrccrrrrrrrrccrrrrrrrcrrrrrrrrrccrrrrr=",
		"=rrccrrrrrrrrccrrrrrrrcrrrrrrrrrccrrrrr=",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrD=",
		"=rrrrrrrccrrrrrrrrrccrrrrrrrrcrrrrrrrrr=",
		"=rrrrrrrccrrrrLrrrrccrrrLrrrrcrrrrLrrrr=",
		"=rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"=rcrrrrrrrrrrrrrccrrrrrrrrcrrrrrrrrccrr=",
		"=rhrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr=",
		"========================================" }, 2, 10, false, true },

	// Still night: down the yard, through the gap in the fence and across the beach to the raft (E)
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
		"~~~~~~~~~~~~~~~~~~~~" }, 17, 1, false, true },
};

// The image drawn for each map symbol (the files are in the images folder)
struct TILE_IMAGE { char symbol; char* file; };
TILE_IMAGE tileImages[] =
{
	{ '#', "tile_wall.png" },	{ '.', "tile_floor.png" },		{ ':', "tile_floor.png" },
	{ '|', "tile_bars.png" },	{ 'b', "tile_bed.png" },		{ 'B', "tile_bed_sleeper.png" },
	{ 'S', "tile_scrapevent.png" },	{ 'v', "tile_vent.png" },	{ 'V', "tile_vent.png" },	{ 'o', "tile_grille.png" },		{ 's', "tile_safe.png" },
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
	m_player(0, 0, "char_prisoner.png", 0),
	m_corridorFloor(0, 0, "tile_corridor.png", 0),
	m_raft(0, 0, "tile_raft.png", 0)
{
	m_sailing = false;
	m_pCatcher = NULL;
	m_caught = false;
	m_timeInLight = 0;
	m_pLoopSound = NULL;
	m_pLevel = NULL;
	m_mapWidth = m_mapHeight = 0;
	m_scraping = false;
	m_scrapeProgress = 0;
	m_noise = 0;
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

// Lets the code use the same coordinates as the map strings: column, and row counted from the top
CVector CMyGame::TileCentre(int col, int row)
{
	return CVector(col * TILE_SIZE + TILE_SIZE / 2, (m_mapHeight - 1 - row) * TILE_SIZE + TILE_SIZE / 2);
}

CVector CMyGame::TileCentreAt(CVector pos)
{
	return CVector(floorf(pos.m_x / TILE_SIZE) * TILE_SIZE + TILE_SIZE / 2, floorf(pos.m_y / TILE_SIZE) * TILE_SIZE + TILE_SIZE / 2);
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

// in window coordinates (y up, like everything in GFC): 130 x 28 pixels, 8 pixels from the corner
CRectangle CMyGame::SkipButton()
{
	return CRectangle(GetWidth() - 138, GetHeight() - 36, 130, 28);
}

// in window coordinates: 180 x 44 pixels, in the middle of the window, under the "CAUGHT!" or "ESCAPED" message
CRectangle CMyGame::ReplayButton()
{
	return CRectangle(GetWidth() / 2 - 90, GetHeight() / 2 - 150, 180, 44);
}

// GFC's CSound loads a sound file as SDL_mixer "music", which plays one sound at a time. So the game keeps
// one looping sound - it starts it when the noise begins, pauses it when the player is quiet, and carries on
// from there next time. (GFC's CSoundPlayer cannot stop or check music, so SDL_mixer is called directly for that.)
void CMyGame::PlayLoop(CSound* pSound)
{
	if (pSound == NULL)
	{
		if (Mix_PlayingMusic() && !Mix_PausedMusic())
			Mix_PauseMusic();						// quiet: pause the sound
	}
	else if (pSound != m_pLoopSound || !Mix_PlayingMusic())
	{
		m_soundPlayer.Play(pSound, -1);				// a new sound: start it, looping (-1) until stopped
		m_pLoopSound = pSound;
	}
	else if (Mix_PausedMusic())
		Mix_ResumeMusic();							// the same noise again: carry on where it stopped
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

// Plays the animation for the movement mode ("walk", "run" or "crawl") in the direction the sprite faces.
// When facing diagonally, the horizontal direction is used. A sprite that stops stands ("idle") - or, when
// crawling, lies still ("lie") - facing the same way.
void CMyGame::UpdateAnimation(CSprite* pSprite, char* mode)
{
	CVector facing = pSprite->GetNormalisedVelocity();		// kept by SetSpeed(0), so a sprite standing still can face a direction
	bool moving = pSprite->GetSpeed() > 0;
	bool crawling = strcmp(mode, "crawl") == 0;

	// direction letter: from the facing direction, or (if there is none) the current one - the last letter of the animation name
	const char* current = pSprite->GetCurrentAnimation();
	char direction = current ? current[strlen(current) - 1] : 'D';
	if (facing.Length() > 0)
	{
		if (fabs(facing.m_x) >= fabs(facing.m_y))
			direction = facing.m_x > 0 ? 'R' : 'L';
		else
			direction = facing.m_y > 0 ? 'U' : 'D';
	}

	string name;
	int fps;
	if (!moving)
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

// A* algorithm: the Dijkstra algorithm, but the open node chosen next is the one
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

// The "closest node" search from the waypointing workshop - only nodes on the tile symbols listed count
// (for example "o" finds the nearest grille)
int CMyGame::NearestNode(CVector pos, char* symbols)
{
	int nearest = -1;
	for (unsigned i = 0; i < m_graph.size(); i++)
		if (strchr(symbols, TileUnder(m_graph[i].pos)))
			if (nearest < 0 || Distance(m_graph[i].pos, pos) < Distance(m_graph[nearest].pos, pos))
				nearest = i;
	return nearest;
}

void CMyGame::PlanPath(CGuard* pGuard, CVector place)
{
	pGuard->path.clear();

	int startNode = NodeAt(pGuard->GetPosition());
	int goalNode = NodeAt(place);
	vector<int> nodes;
	if (startNode < 0 || goalNode < 0 || !PathFind(m_graph, startNode, goalNode, nodes))
		return;

	// the first node is the tile the guard is already standing on, so it is skipped
	for (unsigned i = 1; i < nodes.size(); i++)
		pGuard->path.push_back(m_graph[nodes[i]].pos);
}

// Seek (behaviour patterns lecture): head straight for a point at the given speed
void MoveTowards(CSprite* pSprite, CVector target, float speed)
{
	pSprite->SetVelocity(Normalise(target - pSprite->GetPosition()) * speed);
}

// Angles in degrees, measured like a compass: 0 is up, 90 is right (GFC measures the angles of a pie the same way)
CVector Direction(float angle)		{ return CVector(sin(angle * M_PI / 180), cos(angle * M_PI / 180)); }
float AngleOf(CVector v)			{ return atan2(v.m_x, v.m_y) * 180 / M_PI; }

// Waypointing: drop the points already reached, then seek the next one. An empty path means "arrived".
void CMyGame::FollowPath(CGuard* pGuard, float speed)
{
	while (!pGuard->path.empty() && Distance(pGuard->GetPosition(), pGuard->path.front()) < WAYPOINT_REACHED)
		pGuard->path.pop_front();

	if (pGuard->path.empty())
		pGuard->SetSpeed(0);		// arrived: stop, but keep facing the same way
	else
		MoveTowards(pGuard, pGuard->path.front(), speed);
}


/////////////////////////////////////////////////////
// Guard perception (level 2): the flashlight

// Line of sight on a tile map: test points along the line, a small step apart. Any tile on the way that is not
// listed in clear blocks it. (In the ducts the light passes only along the corridors - also where they run
// under the ducts; on the roof it passes over everything but the chimneys.)
bool CMyGame::LineOfSight(CVector from, CVector to, char* clear)
{
	int steps = (int)(Distance(from, to) / 8) + 1;
	for (int i = 1; i < steps; i++)
		if (!strchr(clear, TileUnder(from + (to - from) * ((float)i / steps))))
			return false;
	return true;
}

// The flashlight beam is a vision cone: a point is lit if it is close enough, no more than FLASHLIGHT_ANGLE
// away from the direction the guard faces, and there is no wall in between (line of sight).
// The spot right above the guard is always lit - he shines the light up through the grille he stands under.
bool CMyGame::InFlashlight(CGuard* pGuard, CVector pos)
{
	CVector toPos = pos - pGuard->GetPosition();
	float distance = toPos.Length();
	if (distance < TILE_SIZE / 2)
		return true;
	if (distance > FLASHLIGHT_RANGE)
		return false;

	// the dot product of two unit vectors is the cosine of the angle between them
	float cosAngle = Dot(Normalise(toPos), pGuard->GetNormalisedVelocity());	// the velocity's direction is the way he faces
	if (cosAngle < cos(FLASHLIGHT_ANGLE * M_PI / 180))
		return false;

	return LineOfSight(pGuard->GetPosition(), pos, GUARD_WALKABLE);
}


/////////////////////////////////////////////////////
// Guard AI: a finite state machine
//
//   PATROL --hears a noise--> INVESTIGATE --catches the player--> ALARM (caught)
//      ^                           |          (level 1: still scraping while he looks;
//      |                 looked for 3 s,       level 2: at the grille he checks, in his light)
//      |                 nothing found
//      |                           v
//      +---back on his route---- RETURN --hears a noise again--> INVESTIGATE

void CMyGame::AddGuard(vector<CVector> route)
{
	CGuard* pGuard = new CGuard;
	LoadCharacter(pGuard, "char_guard.png");
	pGuard->route = route;
	pGuard->SetPosition(route[0]);
	pGuard->routeIndex = 1 % route.size();		// he starts on the first waypoint, so he walks to the second
	pGuard->SetAnimation("idleD");
	ChangeState(pGuard, PATROL);
	m_guards.push_back(pGuard);
}

// Hearing (agent perception): a noise is heard within a radius. Sound goes through walls and bars,
// so a distance check is enough. m_noise is how far the player's noise carries right now - 0 when he is silent.
bool CMyGame::CanHear(CGuard* pGuard)
{
	return Distance(pGuard->GetPosition(), m_player.GetPosition()) < m_noise;
}

// The place a guard checks in the ducts (level 2): the grille he went to, and the duct tiles right next to it
// (one tile away, not diagonally - the diagonal is 1.4 tiles away)
bool CMyGame::IsBeingChecked(CGuard* pGuard, CVector tilePos)
{
	return pGuard->state == INVESTIGATE && TileUnder(pGuard->checkPos) == 'o'
		&& strchr("vVo", TileUnder(tilePos)) && Distance(tilePos, pGuard->checkPos) < 1.2f * TILE_SIZE;
}

// Sight (agent perception, level 2): only an alerted guard looks up into the ducts - the one checking a grille.
// Once his flashlight reaches that grille, he sees the player on it or right next to it. Patrolling guards
// never see the player, and nor does anyone looking at the rest of the duct.
bool CMyGame::CanSee(CGuard* pGuard)
{
	return IsBeingChecked(pGuard, TileCentreAt(m_player.GetPosition())) && InFlashlight(pGuard, pGuard->checkPos);
}

// Entry actions: run ONCE, when the guard enters a new state.
// (WHEN to change state is decided by the transitions in UpdateGuard.)
void CMyGame::ChangeState(CGuard* pGuard, GUARD_STATE newState)
{
	pGuard->state = newState;
	switch (newState)
	{
	case PATROL:
		break;		// nothing to set up: routeIndex already points to the next waypoint

	case INVESTIGATE:
	{
		// A* to the place to check: for a noise in the ducts, the grille nearest to it (he will shine his flashlight
		// up through it); otherwise the place nearest to the noise that a guard can reach (level 1: in front of the cell)
		pGuard->noisePos = m_player.GetPosition();
		bool inDucts = strchr(CRAWL_TILES, TileUnder(pGuard->noisePos)) != NULL;
		int spot = NearestNode(pGuard->noisePos, inDucts ? "o" : GUARD_WALKABLE);
		pGuard->checkPos = spot >= 0 ? m_graph[spot].pos : pGuard->GetPosition();
		PlanPath(pGuard, pGuard->checkPos);
		pGuard->lookTimer = LOOK_TIME;
		break;
	}

	case RETURN:
		// A* back to his route: to the waypoint he was walking to when he heard the noise, so he carries on with
		// his round. (Testing showed that going to the NEAREST waypoint often sent him back the way he came, past
		// the cell again - he heard the player again and never finished a round.)
		PlanPath(pGuard, pGuard->route[pGuard->routeIndex]);
		break;

	case ALARM:
		// caught in the act
		pGuard->SetSpeed(0);
		m_pCatcher = pGuard;
		m_caught = true;
		GameOver();
		break;
	}
}

// Actions and transitions: run EVERY frame. Nothing here waits - the state, the route index and the
// look timer remember where the guard is, and every frame he does one small step.
void CMyGame::UpdateGuard(CGuard* pGuard, float dt)
{
	switch (pGuard->state)
	{
	case PATROL:
		// action: walk the route in a loop (after the last waypoint, % takes him back to the first)
		if (Distance(pGuard->GetPosition(), pGuard->route[pGuard->routeIndex]) < WAYPOINT_REACHED)
			pGuard->routeIndex = (pGuard->routeIndex + 1) % pGuard->route.size();
		MoveTowards(pGuard, pGuard->route[pGuard->routeIndex], PATROL_SPEED);

		// transition
		if (CanHear(pGuard))
			ChangeState(pGuard, INVESTIGATE);
		break;

	case INVESTIGATE:
	{
		bool arrived = pGuard->path.empty();
		if (!arrived)
			FollowPath(pGuard, INVESTIGATE_SPEED);			// action: hurry to the place to check
		else
		{
			// action: stand still, look (and shine the flashlight) towards the noise and count down
			pGuard->SetNormalisedVelocity(pGuard->noisePos - pGuard->GetPosition());
			pGuard->SetSpeed(0);
			pGuard->lookTimer -= dt;
		}

		// transitions: seen at the grille he checks (level 2), or caught scraping while he looks (level 1); or nothing found
		if (CanSee(pGuard) || (arrived && m_scraping))
			ChangeState(pGuard, ALARM);
		else if (arrived && pGuard->lookTimer <= 0)
			ChangeState(pGuard, RETURN);
		break;
	}

	case RETURN:
		// action
		FollowPath(pGuard, PATROL_SPEED);

		// transitions
		if (CanHear(pGuard))
			ChangeState(pGuard, INVESTIGATE);
		else if (pGuard->path.empty())
			ChangeState(pGuard, PATROL);
		break;

	case ALARM:
		break;		// the game is over
	}
}


/////////////////////////////////////////////////////
// Searchlight AI (level 3): another finite state machine
//
//   SWEEP --sees the player--> TRACK --loses him--> SEARCH --nothing for 3 s--> SWEEP
//                                ^                    |
//                                +--sees him again----+
//
// Whatever the state, the player is caught after CAUGHT_IN_LIGHT seconds in a beam (see OnUpdate).

void CMyGame::AddSearchlight(int col, int row, float angle, float sweepSpeed)
{
	SEARCHLIGHT light;
	light.pos = TileCentre(col, row);
	light.angle = angle;
	light.sweepSpeed = sweepSpeed;
	light.state = SWEEP;
	light.searchTimer = 0;
	m_lights.push_back(light);
}

// Sight: the beam is a vision cone, like a guard's flashlight but much longer - and the chimneys block it
bool CMyGame::InBeam(SEARCHLIGHT& light, CVector pos)
{
	CVector toPos = pos - light.pos;
	if (toPos.Length() > SEARCHLIGHT_RANGE)
		return false;
	if (Dot(Normalise(toPos), Direction(light.angle)) < cos(SEARCHLIGHT_ANGLE * M_PI / 180))
		return false;
	return LineOfSight(light.pos, pos, ROOF_OPEN);
}

// Seek, but for an angle: turn the shorter way round towards the target - no faster than TRACK_TURN_SPEED,
// so a running player can get away
void CMyGame::TurnTowards(SEARCHLIGHT& light, CVector target, float dt)
{
	float difference = AngleOf(target - light.pos) - light.angle;
	while (difference > 180) difference -= 360;
	while (difference < -180) difference += 360;
	float maxTurn = TRACK_TURN_SPEED * dt;
	light.angle += max(-maxTurn, min(difference, maxTurn));
}

// Actions and transitions, every frame
void CMyGame::UpdateSearchlight(SEARCHLIGHT& light, float dt)
{
	bool seesPlayer = InBeam(light, m_player.GetPosition());
	switch (light.state)
	{
	case SWEEP:
		light.angle += light.sweepSpeed * dt;			// action: keep turning round
		if (seesPlayer)
			light.state = TRACK;
		break;

	case TRACK:
		light.lastSeen = m_player.GetPosition();		// action: follow the player
		TurnTowards(light, light.lastSeen, dt);
		if (!seesPlayer)
		{
			light.state = SEARCH;
			light.searchTimer = SEARCH_TIME;
		}
		break;

	case SEARCH:
	{
		// action: swing the beam to and fro around the place where the player was last seen
		light.searchTimer -= dt;
		float swing = SEARCH_SWING * sin((SEARCH_TIME - light.searchTimer) * 2);
		light.angle = AngleOf(light.lastSeen - light.pos) + swing;
		if (seesPlayer)
			light.state = TRACK;
		else if (light.searchTimer <= 0)
			light.state = SWEEP;
		break;
	}
	}
	light.angle = fmod(light.angle + 360, 360);		// keep the angle between 0 and 360
}


/////////////////////////////////////////////////////
// Per-Frame Callback Funtions (must be implemented!)

void CMyGame::OnUpdate()
{
	if (!IsGameMode())
	{
		PlayLoop(NULL);		// paused, caught or escaped: no more scraping or crawling sounds
		return;
	}

	float dt = GetDeltaTime() / 1000.f;		// seconds since the last frame (about 1/60)

	// The escape scene: the raft drifts out to sea, rocking on the waves, with the player standing on it and
	// looking out to sea. When it is out of sight, the game is won.
	if (m_sailing)
	{
		m_raft.SetPosition(m_raft.GetPosition() + CVector(0, -SAIL_SPEED * dt));
		m_raft.SetRotation(6 * sin(GetTime() / 300.f));
		m_player.SetNormalisedVelocity(CVector(0, -1));
		m_player.SetSpeed(0);
		UpdateAnimation(&m_player, "walk");
		m_player.Update(GetTime());
		m_player.SetPosition(m_raft.GetPosition() + CVector(0, 8));
		if (m_raft.GetPosition().m_y < -TILE_SIZE)
			GameOver();
		return;
	}

	// Scraping (level 1): hold E while standing right below the vent - the tile above the player is the vent.
	// It makes noise. Progress grows by dt / SCRAPE_TIME per frame, so it reaches 1 after SCRAPE_TIME seconds.
	bool atVent = TileUnder(m_player.GetPosition() + CVector(0, TILE_SIZE)) == 'S';
	m_scraping = atVent && IsKeyDown(SDLK_e);
	m_noise = m_scraping ? SCRAPE_NOISE : 0;
	if (m_scraping)
	{
		m_scrapeProgress += dt / SCRAPE_TIME;
		m_player.SetNormalisedVelocity(CVector(0, 1));		// face the vent...
		m_player.SetSpeed(0);								// ...and stand still while scraping
		UpdateAnimation(&m_player, "walk");
		m_player.Update(GetTime());		// a sprite whose animation has just changed is only drawn after its next Update (speed is 0, so he does not move)
		if (m_scrapeProgress >= 1)
			NewLevel();										// the vent is open: on to the utility corridors
	}
	else
	{
		// Player control: WASD keys are added together, so two keys give diagonal movement
		CVector dir(0, 0);
		if (IsKeyDown(SDLK_a)) dir.m_x -= 1;
		if (IsKeyDown(SDLK_d)) dir.m_x += 1;
		if (IsKeyDown(SDLK_w)) dir.m_y += 1;
		if (IsKeyDown(SDLK_s)) dir.m_y -= 1;

		// Movement mode: crawling inside the ventilation ducts, running while Shift is held, otherwise walking
		char* mode = "walk";
		float speed = SPEED_PLAYER;
		bool crawling = strchr(CRAWL_TILES, TileUnder(m_player.GetPosition())) != NULL;
		if (crawling)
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
		if (crawling && dir.Length() > 0)
			m_noise = CRAWL_NOISE;						// crawling through the metal ducts makes noise; keeping still does not
	}

	// The sound of the noise the player makes - scraping (level 1) or crawling (level 2) - for as long as he makes it
	PlayLoop(m_scraping ? &m_scrapeSound : m_noise > 0 ? &m_crawlSound : NULL);

	// Level exits: the ladder (to the roof) and the drainpipe (to the yard) lead to the next level; the raft wins the game.
	// (Level 1 is left through the scraped vent, above.)
	char tile = TileUnder(m_player.GetPosition());
	if (tile == 'H' || tile == 'D')
		NewLevel();
	else if (tile == 'E')
	{
		// the escape scene begins: the raft - until now a tile of the map - is pushed out to sea, the player on board
		m_sailing = true;
		m_raft.SetPosition(TileCentreAt(m_player.GetPosition()));
		for (CSprite* pTile : m_tiles)
			if (TileUnder(pTile->GetPosition()) == 'E')
				pTile->SetImageFromFile("tile_sand.png");		// it leaves only sand behind
		return;
	}

	// Guards: the state machine decides what to do, then they move with the same collision rules as the player
	for (CGuard* pGuard : m_guards)
	{
		UpdateGuard(pGuard, dt);
		UpdateAnimation(pGuard, pGuard->state == INVESTIGATE ? "run" : "walk");
		MoveWithCollision(pGuard, GUARD_WALKABLE);
	}

	// Searchlights: their state machines, and how long the player has been in the light without a break
	bool inLight = false;
	for (SEARCHLIGHT& light : m_lights)
	{
		UpdateSearchlight(light, dt);
		if (InBeam(light, m_player.GetPosition()))
			inLight = true;
	}
	m_timeInLight = inLight ? m_timeInLight + dt : 0;
	if (m_timeInLight >= CAUGHT_IN_LIGHT)
	{
		m_caught = true;
		GameOver();
	}
}

// The flashlight beam: a cone (a slice of a circle) in the direction the guard faces, and a small pool
// of light around him - the light he shines up through a grille he stands under
void CMyGame::DrawFlashlight(CGraphics* g, CGuard* pGuard)
{
	CColor light(255, 225, 140, 80);
	CVector facing = pGuard->GetNormalisedVelocity();
	if (facing.Length() > 0)
	{
		int angle = (int)AngleOf(facing) + 360;		// + 360 keeps the pie's angles positive
		g->FillPie(pGuard->GetPosition(), FLASHLIGHT_RANGE, angle - FLASHLIGHT_ANGLE, angle + FLASHLIGHT_ANGLE, light);
	}
	g->FillCircle(pGuard->GetPosition(), TILE_SIZE / 2, light);
}

// A searchlight's beam: rays spread across the cone, each stopping at the first chimney it meets - so the
// chimneys cast shadows. The lamp and the ends of the rays make a polygon, filled with see-through light.
// Its colour shows the searchlight's state: white while sweeping, red while tracking, orange while searching.
void CMyGame::DrawSearchlight(CGraphics* g, SEARCHLIGHT& light)
{
	const int RAYS = 30;
	CVectorI points[RAYS + 2];
	points[0] = light.pos;
	for (int i = 0; i <= RAYS; i++)
	{
		CVector direction = Direction(light.angle - SEARCHLIGHT_ANGLE + 2.f * SEARCHLIGHT_ANGLE * i / RAYS);
		float length = 0;
		while (length < SEARCHLIGHT_RANGE && strchr(ROOF_OPEN, TileUnder(light.pos + direction * (length + 8))))
			length += 8;
		points[i + 1] = light.pos + direction * length;
	}
	CColor color = light.state == SWEEP ? CColor(255, 250, 200, 110) : light.state == TRACK ? CColor(255, 80, 60, 130) : CColor(255, 170, 50, 120);
	g->FillPolygon(points, RAYS + 2, color);
	g->FillCircle(light.pos, 12, CColor(255, 250, 220));		// the lamp
}

// Dark levels are drawn in two layers, like the real building. Below: the corridor floors, dimly lit, with the
// guards and their flashlights. On top: the ducts and walls - a guard under a duct is hidden, and so is the part
// of his beam that falls on a wall. Up there the player sees only near himself; a grille is also seen when a
// flashlight shines on it from below, and through its slots the light and the guard show. The place a guard
// is checking is lit brightly and marked with a warning sign, so the player knows where not to be.
// (A see-through rectangle needs FillRect with a corner radius of 1: without one it ignores the transparency,
// and with 0 it only draws the outline.)
void CMyGame::DrawDarkLevel(CGraphics* g)
{
	CColor dim(0, 0, 0, 110), dimmer(0, 0, 0, 170);
	auto seen = [this](CVector pos) { return Distance(pos, m_player.GetPosition()) < SIGHT_RADIUS; };

	// below: the corridor floors (a little brighter near the player), the flashlights and the guards
	for (CSprite* pTile : m_tiles)
	{
		CVector pos = pTile->GetPosition();
		if (!strchr(GUARD_WALKABLE, TileUnder(pos)))
			continue;
		m_corridorFloor.SetPosition(pos);
		m_corridorFloor.Draw(g);
		g->FillRect(CRectangle(pos.m_x - TILE_SIZE / 2, pos.m_y - TILE_SIZE / 2, TILE_SIZE - 1, TILE_SIZE - 1), seen(pos) ? dim : dimmer, 1);
	}
	for (CGuard* pGuard : m_guards)
		DrawFlashlight(g, pGuard);
	for (CGuard* pGuard : m_guards)
		pGuard->Draw(g);

	// on top: the ducts and walls
	for (CSprite* pTile : m_tiles)
	{
		CVector pos = pTile->GetPosition();
		char tile = TileUnder(pos);
		if (tile == '_')
			continue;			// an open corridor: nothing above it

		bool lit = false, checked = false;
		for (CGuard* pGuard : m_guards)
		{
			if (tile == 'o' && InFlashlight(pGuard, pos))
				lit = true;
			if (IsBeingChecked(pGuard, pos))
				checked = true;
		}

		if (checked)
		{
			pTile->Draw(g);		// the place a guard is checking: brightly lit, as a warning
			g->FillRect(CRectangle(pos.m_x - TILE_SIZE / 2, pos.m_y - TILE_SIZE / 2, TILE_SIZE - 1, TILE_SIZE - 1), CColor(255, 160, 40, 110), 1);
		}
		else if (lit)
			pTile->Draw(g);		// a grille lit from below
		else if (seen(pos))
		{
			pTile->Draw(g);
			g->FillRect(CRectangle(pos.m_x - TILE_SIZE / 2, pos.m_y - TILE_SIZE / 2, TILE_SIZE - 1, TILE_SIZE - 1), dim, 1);
		}
		else if (tile != 'o')
			g->FillRect(CRectangle(pos.m_x - TILE_SIZE / 2, pos.m_y - TILE_SIZE / 2, TILE_SIZE, TILE_SIZE), CColor::Black());	// the dark
	}

	// a warning sign on every grille a guard is checking
	for (CGuard* pGuard : m_guards)
		if (IsBeingChecked(pGuard, pGuard->checkPos))
		{
			CVector c = pGuard->checkPos;
			g->FillTriangle(c + CVector(-18, -14), c + CVector(18, -14), c + CVector(0, 18), CColor(255, 210, 0));
			g->DrawTriangle(c + CVector(-18, -14), c + CVector(18, -14), c + CVector(0, 18), CColor::Black());
			*g << font(20) << color(CColor::Black()) << center << xy(c.m_x, c.m_y - 12) << "!" << left << flush;
		}
}

void CMyGame::OnDraw(CGraphics* g)
{
	// the world, seen through the camera
	SetCamera(g);
	if (m_pLevel && m_pLevel->dark)
		DrawDarkLevel(g);		// draws the guards, too (under the ducts)
	else
	{
		m_tiles.for_each(&CSprite::Draw, g);
		for (CGuard* pGuard : m_guards)
			pGuard->Draw(g);
	}
	if (m_sailing)
		m_raft.Draw(g);		// the escape scene: the raft sailing away
	// night outside: everything is dark blue - except where a searchlight shines
	if (m_pLevel && m_pLevel->night)
		g->FillRect(CRectangle(0, 0, m_mapWidth * TILE_SIZE - 1, m_mapHeight * TILE_SIZE - 1), CColor(0, 0, 25, 170), 1);
	for (SEARCHLIGHT& light : m_lights)
		DrawSearchlight(g, light);

	// the sleeping prisoners: a "z" floats up from each of their beds, every one at his own pace
	for (CSprite* pTile : m_tiles)
		if (TileUnder(pTile->GetPosition()) == 'B')
		{
			CVector pos = pTile->GetPosition();
			float rise = fmod(GetTime() / 1000.f + pos.m_x / 100, 2.f) * 12;
			*g << font(16) << color(CColor(200, 220, 255)) << xy(pos.m_x + 12, pos.m_y + 8 + rise) << "z" << flush;
		}
	if (m_noise > 0)
		g->DrawCircle(m_player.GetPosition(), m_noise, CColor(230, 120, 40));		// how far the noise can be heard
	m_player.Draw(g);

	// "?" above a guard checking a noise, "!" when he has caught the player
	for (CGuard* pGuard : m_guards)
	{
		if (pGuard->state == INVESTIGATE || pGuard->state == ALARM)
		{
			CVector above = pGuard->GetPosition() + CVector(-6, 44);
			*g << font(28) << color(pGuard->state == ALARM ? CColor::Red() : CColor::Yellow()) << xy(above.m_x, above.m_y)
			   << (pGuard->state == ALARM ? "!" : "?") << flush;
		}
	}
	if (m_pCatcher)
		g->DrawLine(m_pCatcher->GetPosition(), m_player.GetPosition(), 4, CColor::Red());

	// text stays in place on the screen, so the camera scroll is switched off for it
	g->ResetScrollPos();
	if (m_pLevel)
		*g << font(20) << color(CColor::White()) << top << left << m_pLevel->name << endl;

	// what to do in this level
	if (GetLevel() == 1)
		*g << font(18) << color(CColor::White()) << "Vent: " << (int)(m_scrapeProgress * 100) << " %   (hold E below the vent to scrape)" << endl;
	if (GetLevel() == 2)
		*g << font(18) << color(CColor::White()) << "Find the way out in the dark. A guard who hears you checks the nearest grille - keep off it and the tiles next to it!" << endl;
	if (GetLevel() == 3)
		*g << font(18) << color(CColor::White()) << "Cross the roof to the drainpipe. Keep out of the searchlights - hide behind the chimneys!" << endl;
	if (GetLevel() == 4 && !m_sailing && !IsGameOver())
		*g << font(18) << color(CColor::White()) << "Through the gap in the fence and down to the raft on the beach!" << endl;
	if (m_noise > 0)
		*g << font(18) << color(CColor(255, 160, 60)) << (m_scraping ? "Scraping" : "Crawling") << "... the guards can hear you!" << endl;
	if (m_timeInLight > 0 && !m_caught)
		*g << font(18) << color(CColor(255, 90, 70)) << "You are in the light! Caught in " << (int)((CAUGHT_IN_LIGHT - m_timeInLight) * 10) / 10.f << " s" << endl;

	// the "skip level" button (for testing: click it to go straight on to the next level)
	if (IsGameMode() && GetLevel() < LEVEL_COUNT)
	{
		g->FillRect(SkipButton(), CColor(50, 55, 65, 220), 6);
		g->DrawRect(SkipButton(), CColor::White(), 6);
		*g << font(16) << color(CColor::White()) << center << xy(SkipButton().GetCenterX(), SkipButton().Bottom() + 8) << "Skip level  >" << left << flush;
	}

	// the end of the game: caught, or escaped - and a button to play again
	if (m_caught)
		*g << font(48) << color(CColor::Red()) << vcenter << center << "CAUGHT!" << endl;
	else if (IsGameOver())
		*g << font(48) << color(CColor(255, 230, 150)) << vcenter << center << "YOU ESCAPED FROM ALCATRAZ" << endl
		   << font(20) << color(CColor::White()) << "Like Frank Morris and the Anglin brothers in June 1962 - never to be seen again..." << endl;
	if (IsGameOver())
	{
		g->FillRect(ReplayButton(), CColor(50, 55, 65, 230), 8);
		g->DrawRect(ReplayButton(), CColor::White(), 8);
		*g << font(22) << color(CColor::White()) << center << xy(ReplayButton().GetCenterX(), ReplayButton().Bottom() + 12) << "Play again" << left << flush;
	}
}

/////////////////////////////////////////////////////
// Game Life Cycle

// one time initialisation
void CMyGame::OnInitialize()
{
	// Prepare the Player for the first use (the map tiles are created in OnStartLevel)
	LoadCharacter(&m_player, "char_prisoner.png");

	// Sound effects (GFC finds them in the sounds folder). They are OGG files converted from the original MP3s:
	// GFC's SDL_mixer plays MP3 with smpeg.dll, which needs a library (libstdc++-6.dll) that GFC does not include.
	m_scrapeSound.Load("metal_scrap_sound_effect.ogg");
	m_crawlSound.Load("vent_crawl_sound.ogg");

	// The guards are created level by level, with their patrol routes, in OnStartLevel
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
	// GFC calls OnStartLevel(1) right after this, which sets up the map, the player and the guards
	m_pCatcher = NULL;
	m_caught = false;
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

	// the player starts on the level's start tile
	m_player.SetPosition(TileCentre(m_pLevel->startX, m_pLevel->startY));
	m_player.SetVelocity(0, 0);
	m_player.SetAnimation("idleD");
	m_scraping = false;
	m_scrapeProgress = 0;
	m_noise = 0;

	// guards of this level, each with his patrol route (tile column, row from the top - like the map)
	for (CGuard* pGuard : m_guards)
		delete pGuard;
	m_guards.clear();
	m_pCatcher = NULL;
	m_caught = false;
	m_lights.clear();
	m_timeInLight = 0;
	m_sailing = false;
	Mix_HaltMusic();		// no sound left over from the last level
	m_pLoopSound = NULL;
	// (the start points are chosen so that nobody hears the player during the first few seconds)
	if (nLevel == 1)
	{
		AddGuard({ TileCentre(18, 4), TileCentre(1, 4) });												// up and down the corridor in front of the cells
		AddGuard({ TileCentre(10, 9), TileCentre(10, 4), TileCentre(1, 4), TileCentre(1, 9) });		// round the lower left block
		AddGuard({ TileCentre(10, 10), TileCentre(10, 2), TileCentre(10, 4), TileCentre(18, 4), TileCentre(18, 10) });	// a look into the alcove, then round the lower right block
	}
	if (nLevel == 2)
	{
		AddGuard({ TileCentre(7, 1), TileCentre(7, 10) });			// up and down the first corridor
		AddGuard({ TileCentre(15, 10), TileCentre(15, 1) });		// the second
		AddGuard({ TileCentre(23, 1), TileCentre(23, 10) });		// the third
		AddGuard({ TileCentre(23, 10), TileCentre(7, 10) });		// along the bottom corridor that joins them
	}

	// searchlights of this level, on the 'L' tiles of the map: start direction and sweeping speed (degrees per second)
	if (nLevel == 3)
	{
		AddSearchlight(7, 2, 180, 40);
		AddSearchlight(14, 7, 0, -36);
		AddSearchlight(24, 7, 120, 38);
		AddSearchlight(25, 2, 90, 44);
		AddSearchlight(34, 7, 270, -40);
	}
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
	// the "skip level" button (for testing)
	if (IsGameMode() && GetLevel() < LEVEL_COUNT && SkipButton().Contains(x, y))
		NewLevel();

	// the "play again" button at the end of the game (F2 does the same)
	if (IsGameOver() && ReplayButton().Contains(x, y))
		NewGame();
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
