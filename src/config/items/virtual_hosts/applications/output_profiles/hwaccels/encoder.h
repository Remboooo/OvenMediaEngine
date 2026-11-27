//==============================================================================
//
//  OvenMediaEngine
//
//  Created by Hyunjun Jang
//  Copyright (c) 2020 AirenSoft. All rights reserved.
//
//==============================================================================
#pragma once

namespace cfg
{
	namespace vhost
	{
		namespace app
		{
			namespace oprf
			{
				struct Encoder : public Item
				{
				protected:
					bool _enable		= false;
					ov::String _modules = "";

				public:
					CFG_DECLARE_CONST_REF_GETTER_OF(IsEnable, _enable);
					CFG_DECLARE_CONST_REF_GETTER_OF(GetModules, _modules);

				protected:
					void MakeList() override
					{
						// Fork: upstream (#2202) disabled GPU acceleration in the open-source edition by forcing this to software;
						// the fork keeps NVENC / NVDEC (bee433e00, 0e2f6b865), so honour it. Same effect as <HardwareAcceleration>.
						Register<Optional>("Enable", &_enable);
						Register<Optional>("Modules", &_modules);
					}
				};
			}  // namespace oprf
		}  // namespace app
	}  // namespace vhost
}  // namespace cfg