Records its input ``u`` (a number, a vector or a matrix) as the signal ``name`` of the run's results, its own id
when ``name`` is empty; **Save results…** carries it. ``unit`` is the wired output's unless set.
``every`` keeps every n-th sample and ``limit`` only the last n of those (0: all). With ``limit`` the samples reach
the results when the run ends, is stopped or fails; a station whose module itself breaks loses them.
It samples every step, or with ``sample_time`` > 0 at ``sample_offset + k · sample_time``.
``interpolation`` is ``hold`` for a discrete signal and ``linear`` otherwise, unless set.
With ``file`` (a ``.pbr``, relative to the flow's folder, inside its hub) the signal is also saved on its own when
the run ends, over what was there.
