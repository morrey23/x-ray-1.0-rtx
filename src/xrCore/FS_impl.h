#ifndef FS_IMPL_H_INCLUDED
#define FS_IMPL_H_INCLUDED

// Included by FS.h between IReaderBase and IReader: the exported IReader instantiates its base
// at once, so the body has to be known by then.
// Heuristics: chunks are mostly read in order, so the one after the last found is tried first.

template <typename T>
IC	u32 IReaderBase<T>::find_chunk	(u32 ID, BOOL* bCompressed)
{
	u32	dwSize, dwType;

	bool success = false;

	if ( m_last_pos != 0 )
	{
		impl().seek(m_last_pos);
		dwType = r_u32();
		dwSize = r_u32();

		if ( (dwType & (~CFS_CompressMark)) == ID )
		{
			success = true;
		}
	}

	if ( !success )
	{
		rewind();
		while ( !eof() )
		{
			dwType = r_u32();
			dwSize = r_u32();
			if ( (dwType & (~CFS_CompressMark)) == ID )
			{
				success = true;
				break;
			}
			else
			{
				impl().advance(dwSize);
			}
		}

		if ( !success )
		{
			m_last_pos = 0;
			return 0;
		}
	}

	VERIFY ((u32)impl().tell() + dwSize <= (u32)impl().length());
	if (bCompressed) *bCompressed = dwType & CFS_CompressMark;

	const int dwPos = impl().tell();
	if ( dwPos + dwSize < (u32)impl().length() )
	{
		m_last_pos = dwPos + dwSize;
	}
	else
	{
		m_last_pos = 0;
	}

	return dwSize;
}

#endif // #ifndef FS_IMPL_H_INCLUDED
