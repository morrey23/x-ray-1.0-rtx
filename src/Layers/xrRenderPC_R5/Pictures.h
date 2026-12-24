#pragma once

#include "HW12.h"

// The textures of what is drawn one by one, particles and the interface, each by its name. One may be a film of many pictures: a file .seq.
class CPictures
{
public:
							CPictures			();

	// Their descriptors lie in this heap, from first on, for as many as there is room for.
	void					Create				(ID3D12DescriptorHeap* heap, u32 first, u32 room);
	// Reads it unless that is done already; the list has to be open.
	void					Load				(const shared_str& name);
	// False as well if it was one of a saved game and the game has written it anew.
	bool					IsLoaded			(const shared_str& name) const;
	// The number of the one to show now, the first is 0; u32(-1) if there is none. If it is not loaded yet, the list has to be open.
	u32						Get					(const shared_str& name);

	u32						GetCount			() const	{ return m_pictures.size(); }
	u64						GetSize				() const;	// bytes of the memory of the GPU

private:
	// One picture, or many that follow each other as in a film.
	struct STexture
	{
		u32						first;
		u32						count;
		u32						milliseconds;	// that each of them is shown
		u32						age;			// of the file of a saved game, of all others 0
		bool					cycles;			// there and back
	};

	static u32				GetAge				(const shared_str& name);

	CHW12::ComPtr<ID3D12DescriptorHeap>	m_heap;
	u32									m_first;
	u32									m_room;
	xr_map<shared_str, STexture>		m_textures;
	xr_vector<CHW12::ComPtr<ID3D12Resource> >	m_pictures;
};
