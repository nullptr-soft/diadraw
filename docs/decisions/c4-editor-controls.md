# C4 editor controls

Every app's Add offers the c4 library's kinds, as it offers the flowchart's, uml's and er's.

- **Add > C4** lists the library's kinds by the `category` its manifest gives each (Containers:
  the browser and mobile apps; Deployment: the environment, the deployment and infrastructure
  nodes, and the instance), with the `use` line written in the same change (principle 7: one
  gesture writes the kind and what it needs). C4's own kinds (person, system, container,
  component, database, queue) are built in and stay under Basic. It is one more library in the
  principle 8 exception for Add's libraries (listed there); a manifest key saying that Add offers
  a library's kinds would end that exception and both lists of libraries.
- **An instance is added as `instance1 = c4.instance`**, with no name of its own, so once its `of`
  is written it is drawn with the name of what it is an instance of; a name such as "New instance"
  would hide that. The manifest says so with the key it already has: `c4.instance` takes
  `hideName`, which Add reads for every library kind (as for UML's initial node), so Add names no
  kind. A drawing key, it hides only a name the instance does not have: a view draws the instance
  with the name of what it is `of`, and the draw.io export labels it so too. An instance without
  `of` is drawn without a name, with the warning "write `of` and a system or a container".
- **Add does not guess `of`**, and does not put the instance in the selection: it goes into the
  view's scope like any kind not drawn as a row, so one with a container or a deployment node
  selected is neither an instance of it nor placed in it. What it is of is written in the Facts
  field (`of api`), and the instance is moved into its node.
