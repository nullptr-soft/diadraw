# An instance's lines are drawn, not written

A C4 deployment diagram joins the instances it shows with the relationships between what they
are instances of: the web application's instances call the API's instances because the web
application calls the API. Structurizr copies each such relationship onto every pair of
instances in one environment, and its JSON lists the copies. DiaDraw's Structurizr importer wrote
them out as lines marked `replicated`, hundreds of them in a large workspace, and a hand-written
file had to write each one again. This is decision 6 of the "Semantic C4 model for DiaDraw"
design, with the importers' half of decision 5 (stream 4).

- **The view draws them** (principle 5). A view draws a line between two `c4.instance`s in one
  `c4.environment` for each line the model has between what they are `of`
  (`views_instances.cpp`), with that line's label, classifiers, kind, tags and look: the blocks
  that name the line style its copies too. It is the rule a view already has for a line between
  hidden descendants, one level over: nothing is written twice, and renaming or removing the
  container's line changes every deployment diagram. Two lines between the web application and
  the API are two lines between their instances, as Structurizr draws them.
- **Lifted, the first line wins.** A line between elements inside what the instances are of (the
  web application's component calling the API's), or one whose instances the view draws only as
  their nodes, is drawn after the direct ones, and only the first between two boxes, as any
  lifted line is.
- **A written line wins.** A line written between two instances, or between any two boxes the
  view draws, is drawn as written, and no drawn line is added beside it. A line from an
  infrastructure node is written, since an infrastructure node is an instance of nothing.
- **One environment.** Instances in different environments, or in none, are not joined: live
  does not call staging. Structurizr's deployment groups, which narrow this further, are not
  read yet; their names stay in the instance's `deploymentGroups` property, and the import says
  so.
- **An imported line's copies look as it does.** A copy of a line from draw.io keeps its
  draw.io look, with the blocks that name the line over it, as the line itself does.
- **It is drawn, not part of the model.** Like a lifted line it is `implied`: the canvas does not
  select, move or delete it as a line. It is named as a line written between the two boxes would
  be (`live.web->live.api`, then `#2`), which the automatic layouts key it by. `route` and
  `connector` name model lines, so they cannot bend or cut a drawn line yet, and a `connector` on
  the container's line does not cut its copies. To change one, change the line between what the
  instances are of, or write a line between the instances.
- **The importers write the c4 kinds.** Structurizr DSL and JSON: each deployment environment is
  a `c4.environment` holding its top-level nodes (named by the DSL's identifier when it has one),
  a deployment node a `c4.node` with `instances` when there is more than one, an infrastructure
  node a `c4.infrastructure`, and a container or software system instance a `c4.instance of`
  what it instantiates, which says only what that does not: its name, description, technology,
  tags and style when they are its own. An unnamed instance of a top-level system is named
  `sInstance`, not `s`: names resolve from the innermost scope out, so `s = c4.instance of s`
  would be an instance of itself; another name that hides what `of` names (a node named as the
  system) is reported, not renamed. An instance of something the workspace does not have stays
  the box it was written as, with its `instanceOf` property. The `environment` and `instanceOf` properties are gone, since the model
  says them now, and so are the copied lines (a JSON relationship with a
  `linkedRelationshipId` between two instances). C4-PlantUML has no instances or environments:
  a `Deployment_Node` or `Node` is a `c4.node` with its type as its technology, and the
  containers inside it stay containers.

Not yet: a JSON workspace's bends on a copied instance line are not kept, since the line is no
longer written; the import reports them. A view `of` an environment shows its nodes, not what is
inside them, so the importer lists a deployment view's elements by name, as before. `route`
reports a drawn line as no line; saying why is the parser's, left to a change of its own.
