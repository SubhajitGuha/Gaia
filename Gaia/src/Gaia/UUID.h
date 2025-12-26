#pragma once

#include <xhash>
namespace Gaia
{
	class UUID
	{
	public:
		UUID() = delete;
		template<class T>
		UUID(T val)
		{
			std::hash<T> t_hash;
			m_uuid = t_hash(val);
		}

		operator uint64_t()
		{
			return m_uuid;
		}
	private:
		uint64_t m_uuid;
	};
}