Wrong cup
When should an assistive robot take initiative and when should it request user input? This work presents an engineering and decision analysis approach to address this question.
From my UNIV 202 photo-based narrative ‘A Perfect Grip on the Wrong Cup’ at Korea University, I have constructed a simulation and analysis framework implemented using C11, Python and HTML5 Canvas.
Motivation and scenario
Imagine two cups – one containing cold water on the right-hand side of a desk and another containing hot tea on the left. After training an assistive robot to recognise ‘my water is on the right’, it can successfully provide water for you until a friend repositions both cups to free up space for a computer. Later, when requesting water, a robot that follows a fixed spatial convention will skillfully (and without spilling) pick up the wrong cup and present you with hot tea – which burns your mouth!
Two key issues arise: how to manipulate a paper cup (to avoid dropping and squashing it) and which cup the user requires. Building on concepts of co-operative robots (Trout et al., 2025) and human roles in human-robot interaction (Glawe et al., 2026), here we formulate and analyse:
Bayesian intention estimation and reconfiguration detection (`src/decision.c`) which fuses information about user pointing and visual matches with a pre-defined spatial convention that is discarded and adjusted in response to cups being repositioned – signalling a change in the desk configuration.
Three Different Approaches
always_act – An ‘automated’ basic approach which always selects the most probable cup (MAP) and never seeks user input.
cautious_threshold – Requests user input if the most probable cup(s) have probabilities less than some threshold value τ, and adjusts τ following a reconfiguration.
risk_aware_utility – A Bayes optimal solution which balances the differing risks of handling hot (Lburn=12.0) and cold (Lcold=3.0) liquids together with the cost (Cask=1.0) of seeking user input.
