#include "TimeStep.h"

#include <GLFW/glfw3.h>

namespace FLlib
{
	void TimeStep::Update()
	{
		double time = glfwGetTime();
		m_Time = (float)(time - m_LastFrame);
		m_LastFrame = time;
	}
}
