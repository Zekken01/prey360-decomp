// Copyright (C) 2004 Id Software, Inc.
//

#ifndef __STRPOOL_H__
#define __STRPOOL_H__

/*
===============================================================================

	idStrPool

===============================================================================
*/

class idPoolStr : public idStr {
	friend class idStrPool;


public:
						idPoolStr() { numUsers = 0; }
// HUMANHEAD nla
//! NLA - Put back		~idPoolStr() { assert( numUsers == 0 ); }
						~idPoolStr() { 
							if ( numUsers != 0 ) { 
								assert( ! "You need to load and save this map in the editor." );
							} 
						}
// HUMANHEAD END

						// returns total size of allocated memory
	size_t				Allocated( void ) const { return idStr::Allocated(); }
						// returns total size of allocated memory including size of string pool type
	size_t				Size( void ) const { return sizeof( *this ) + Allocated(); }
						// returns a pointer to the pool this string was allocated from
	const idStrPool *	GetPool( void ) const { return pool; }

private:
	idStrPool *			pool;
	mutable int			numUsers;
};

#ifdef _XENON
// XENON: one lock for every string pool, because several threads use idDict. main creates it.
// (0x82E3C8A8, defined in win_main.cpp; name UNVERIFIED)
extern CRITICAL_SECTION	strPoolLock;
#define STRPOOL_ENTER()		EnterCriticalSection( &strPoolLock )
#define STRPOOL_LEAVE()		LeaveCriticalSection( &strPoolLock )
#else
#define STRPOOL_ENTER()
#define STRPOOL_LEAVE()
#endif

class idStrPool {
public:
						idStrPool() { caseSensitive = true; }
#ifdef _XENON
						~idStrPool() { Clear(); }
#endif

	void				SetCaseSensitive( bool caseSensitive );

	int					Num( void ) const { return pool.Num(); }
	size_t				Allocated( void ) const;
	size_t				Size( void ) const;

	const idPoolStr *	operator[]( int index ) const { return pool[index]; }

	const idPoolStr *	AllocString( const char *string );
	void				FreeString( const idPoolStr *poolStr );
	const idPoolStr *	CopyString( const idPoolStr *poolStr );
	void				Clear( void );

private:
	bool				caseSensitive;
	idList<idPoolStr *>	pool;
	idHashIndex			poolHash;
};

/*
================
idStrPool::SetCaseSensitive
================
*/
ID_INLINE void idStrPool::SetCaseSensitive( bool caseSensitive ) {
	this->caseSensitive = caseSensitive;
}

/*
================
idStrPool::AllocString

XENON: the search and the new string share one variable; that is inferred from the registers of idDict::Copy
================
*/
ID_INLINE const idPoolStr *idStrPool::AllocString( const char *string ) {
	int i, hash;
	idPoolStr *poolStr;

	STRPOOL_ENTER();
	hash = poolHash.GenerateKey( string, caseSensitive );
	if ( caseSensitive ) {
		for ( i = poolHash.First( hash ); i != -1; i = poolHash.Next( i ) ) {
			poolStr = pool[i];
			if ( poolStr && poolStr->Cmp( string ) == 0 ) {
				poolStr->numUsers++;
				STRPOOL_LEAVE();
				return pool[i];
			}
		}
	} else {
		for ( i = poolHash.First( hash ); i != -1; i = poolHash.Next( i ) ) {
			poolStr = pool[i];
			if ( poolStr && poolStr->Icmp( string ) == 0 ) {
				poolStr->numUsers++;
				STRPOOL_LEAVE();
				return pool[i];
			}
		}
	}

	poolStr = new idPoolStr;
	*static_cast<idStr *>(poolStr) = string;
	poolStr->pool = this;
	poolStr->numUsers = 1;
	poolHash.Add( hash, pool.Append( poolStr ) );
	STRPOOL_LEAVE();
	return poolStr;
}

/*
================
idStrPool::FreeString
================
*/
ID_INLINE void idStrPool::FreeString( const idPoolStr *poolStr ) {
	int i, hash;
	const idPoolStr *entry;

	assert( poolStr->numUsers >= 1 );
	assert( poolStr->pool == this );

	STRPOOL_ENTER();
	poolStr->numUsers--;
	if ( poolStr->numUsers <= 0 ) {
		hash = poolHash.GenerateKey( poolStr->c_str(), caseSensitive );
		if ( caseSensitive ) { 
			for ( i = poolHash.First( hash ); i != -1; i = poolHash.Next( i ) ) {
				entry = pool[i];
				if ( entry && entry->Cmp( poolStr->c_str() ) == 0 ) {
					break;
				}
			}
		} else {
			for ( i = poolHash.First( hash ); i != -1; i = poolHash.Next( i ) ) {
				entry = pool[i];
				if ( entry && entry->Icmp( poolStr->c_str() ) == 0 ) {
					break;
				}
			}
		}
		assert( i != -1 );
#ifndef _XENON
		if ( i < 0 ) {	// HUMANHEAD: not in the pool
			return;
		}
#endif
		assert( pool[i] == poolStr );
		delete pool[i];
		pool.RemoveIndex( i );
		poolHash.RemoveIndex( hash, i );
	}
	STRPOOL_LEAVE();
}

/*
================
idStrPool::CopyString
================
*/
ID_INLINE const idPoolStr *idStrPool::CopyString( const idPoolStr *poolStr ) {

	assert( poolStr->numUsers >= 1 );

	STRPOOL_ENTER();
	if ( poolStr->pool == this ) {
		// the string is from this pool so just increase the user count
		poolStr->numUsers++;
		STRPOOL_LEAVE();
		return poolStr;
	} else {
		STRPOOL_LEAVE();
		// the string is from another pool so it needs to be re-allocated from this pool.
		return AllocString( poolStr->c_str() );
	}
}

/*
================
idStrPool::Clear
================
*/
ID_INLINE void idStrPool::Clear( void ) {
	int i;

	STRPOOL_ENTER();
	for ( i = 0; i < pool.Num(); i++ ) {
		pool[i]->numUsers = 0;
	}
	pool.DeleteContents( true );
	poolHash.Free();
	STRPOOL_LEAVE();
}

/*
================
idStrPool::Allocated
================
*/
ID_INLINE size_t idStrPool::Allocated( void ) const {
	int i;
	size_t size;

	STRPOOL_ENTER();
	size = pool.Allocated() + poolHash.Allocated();
	for ( i = 0; i < pool.Num(); i++ ) {
		size += pool[i]->Allocated();
	}
	STRPOOL_LEAVE();
	return size;
}

/*
================
idStrPool::Size
================
*/
ID_INLINE size_t idStrPool::Size( void ) const {
	int i;
	size_t size;

	STRPOOL_ENTER();
	size = pool.Size() + poolHash.Size();
	for ( i = 0; i < pool.Num(); i++ ) {
		size += pool[i]->Size();
	}
	STRPOOL_LEAVE();
	return size;
}

#endif /* !__STRPOOL_H__ */
