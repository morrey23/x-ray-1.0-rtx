// The places of the world that the rays have met, and the light that is known to come there from around. By that it goes on from wall to wall, wherever the
// eye looks. In CRayTracer::m_spots there are for each of them: what tells it from the others, 0 if there is none; the frame that asked for it last;
// the light as brightness, and how many rays have brought it; the sums of this frame, that spots_gather.cs adds to it, and how many rays they are.
RWByteAddressBuffer		spots		: register(u27);

static const uint	SPOTS			= 1 << 18;	// CRayTracer::SPOTS
static const uint	SPOT_SIZE		= 40;		// bytes: CRayTracer::SPOT_SIZE
static const uint	SPOT_NEIGHBOURS	= 8;		// so many of them may want the same line
static const uint	NO_SPOT			= 0xffffffff;
static const float	SPOT_STEP		= 0.25;		// metres; a spot is as large as that,
static const float	SPOT_NEAR		= 8;		// and from here on twice as large with every doubling of the distance
static const float	SPOT_BRIGHTEST	= 4;
static const float	SPOT_UNIT		= 16384;	// of the sums: they are whole numbers
static const float	SPOT_KNOWN		= 8;		// rays: fewer of them would only make a noise
static const float	SPOT_ASKED		= 0.25;		// so many of the rays that find a known one ask again what comes there

uint get_mixed(uint n)
{
	n	= (n ^ n >> 16) * 0x85ebca6b;
	n	= (n ^ n >> 13) * 0xc2b2ae35;
	return n ^ n >> 16;
}

// Where it stands among spots; a new one gets a line. Two sides of a thin wall are two places.
uint find_spot(place at)
{
	const float size	= SPOT_STEP * exp2(floor(log2(max(length(at.position - eye) / SPOT_NEAR, 1))));
	// a little aside along the surface, for every ray another way: the edge of a spot is not seen in a mirror
	float3 aside		= float3(get_random(), get_random().x) - 0.5;
	aside				-= at.normal * dot(aside, at.normal);
	const int3 cell		= int3(floor(at.position / size + aside));
	const float3 steep	= abs(at.normal);
	const uint axis		= steep.x > max(steep.y, steep.z) ? 0 : steep.y > steep.z ? 1 : 2;
	const uint side		= axis * 2 + (at.normal[axis] < 0) + 8 * uint(size / SPOT_STEP);
	const uint mixed	= get_mixed(get_mixed(get_mixed(get_mixed(cell.x) + cell.y) + cell.z) + side);
	const uint name		= get_mixed(mixed + cell.x * 73856093 + cell.y * 19349663 + cell.z * 83492791) | 1;
	const uint first	= mixed % (SPOTS / SPOT_NEIGHBOURS) * SPOT_NEIGHBOURS;
	for (uint i = 0; i < SPOT_NEIGHBOURS; ++i)
	{
		const uint spot	= (first + i) * SPOT_SIZE;
		uint was		= spots.Load(spot);
		if (!was)
			spots.InterlockedCompareExchange(spot, 0, name, was);
		if (!was || was == name)
			return spot;
	}
	return NO_SPOT;
}

// The light that comes there from around. False if too few rays have brought it so far.
bool recall(place at, out float3 light, out uint spot)
{
	light	= 0;
	spot	= find_spot(at);
	if (spot == NO_SPOT)
		return false;
	spots.Store(spot + 4, frame);
	const float4 known	= asfloat(spots.Load4(spot + 8));
	light	= known.rgb;
	return known.a >= SPOT_KNOWN;
}

void remember(uint spot, float3 light)
{
	if (spot == NO_SPOT)
		return;
	const uint3 sum	= uint3(min(light, SPOT_BRIGHTEST) * SPOT_UNIT + get_random().x);	// what is too dark for one unit is there now and then
	spots.InterlockedAdd(spot + 24, sum.r);
	spots.InterlockedAdd(spot + 28, sum.g);
	spots.InterlockedAdd(spot + 32, sum.b);
	spots.InterlockedAdd(spot + 36, 1);
}
